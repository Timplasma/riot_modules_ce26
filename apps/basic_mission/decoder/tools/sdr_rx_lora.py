#!/usr/bin/env python3
"""
LoRa receiver for the ground test of TELEMETRY v2 / STAT v2 (GNU Radio 3.10 + gr-lora_sdr).

By default it listens to the 8 channels of the flight frequency plan at the
same time (867.1 to 868.5 MHz : the board hops from one to the next at each
frame). The SDR captures the whole plan (about 1.5 MHz) in one stream, each
channel is extracted digitally and decoded by one LoRa decoder per spreading
factor (SF9 for TELEMETRY v2, SF10 for STAT v2 by default) : 16 decoders.
With --freq, it listens to one channel only.

Every decoded frame is printed and appended to a file as one line:

    SDR t=<unix time> sf=<sf> freq=<channel Hz> crc=<1|0|?> len=<n> phy=<hex>

The PHYPayload (hex) is the LoRaWAN frame : decode it with decode_frame.js
--log, or compute the KPIs with ota_kpi.js.

Examples:
    # live, USRP (NI USRP-2900 / B200) through gr-uhd, antenna on the RX2 port :
    # the 8 channels of the flight plan (board built with SIM_TX_FREQ_HZ=0)
    python3 sdr_rx_lora.py --args "uhd,type=b200" --gain 30
    # one channel only (board built with SIM_TX_FREQ_HZ=869525000)
    python3 sdr_rx_lora.py --freq 869525000 --args "uhd,type=b200" --gain 30
    # live, HackRF / LimeSDR / bladeRF / Pluto through gr-osmosdr
    python3 sdr_rx_lora.py --args "hackrf=0" --gain 20
    python3 sdr_rx_lora.py --args "soapy=0,driver=plutosdr" --gain 40

    # APRS AX.25 beacon of the mission (PROD) : 869.525 MHz, SF11, TinyGS sync word
    python3 sdr_rx_lora.py --freq 869525000 --sf 11 --sync-word 0x12 --args "uhd,type=b200"

    # record the raw IQ too (to replay it later)
    python3 sdr_rx_lora.py --args "uhd,type=b200" --record iq.cf32

    # offline, from a recorded IQ file (complex64) : same channels, --center
    # and --samp-rate as the recording (printed when it starts)
    python3 sdr_rx_lora.py --file iq.cf32 --center 867800000 --samp-rate 2e6
"""

import argparse
import sys
import time

import numpy as np
import pmt
from gnuradio import blocks, filter, gr
from gnuradio.filter import firdes

try:
    import gnuradio.lora_sdr as lora_sdr
except ImportError as e:
    sys.exit("gr-lora_sdr can not be loaded by %s (GNU Radio %s): %s\n"
             "Install it in the same environment as GNU Radio: https://github.com/tapparelj/gr-lora_sdr"
             % (sys.executable, gr.version(), e))

LORA_BW = 125000
LORA_RATE = 250000          # rate given to the LoRa decoders : 2 samples per chip
LORAWAN_SYNC_WORD = 0x34    # public LoRaWAN network

# Flight frequency plan : the 8 LoRa channels of the gateway (lgw_config_868.h :
# fa = 867.5 MHz, fb = 868.5 MHz and the IF of each channel)
PLAN_HZ = [867100000, 867300000, 867500000, 867700000,
           867900000, 868100000, 868300000, 868500000]

HALF_BW = LORA_BW / 2
CENTER_GUARD = 100e3        # SDR centre at least this far from every channel centre
USABLE_BAND = 0.8           # part of the SDR band used (anti-alias filter roll-off)


def parse_channels(text):
    """'plan' or a comma separated list of frequencies in Hz or MHz."""
    if text.strip().lower() == "plan":
        return list(PLAN_HZ)
    out = []
    for f in text.split(","):
        v = float(f)
        out.append(int(round(v * 1e6 if v < 1e5 else v)))
    return sorted(set(out))


def pick_center(channels, offset):
    """SDR centre frequency : its DC spike / LO leakage must stay out of every channel."""
    if len(channels) == 1:
        return channels[0] - offset
    center = (min(channels) + max(channels)) / 2.0
    for shift in [0] + [sign * k * 50e3 for k in range(1, 20) for sign in (1, -1)]:
        c = center + shift
        if all(abs(ch - c) >= CENTER_GUARD for ch in channels):
            return c
    sys.exit("no SDR centre frequency out of the channels: give --center")


def pick_samp_rate(channels, center):
    """Smallest multiple of LORA_RATE (at least 1 MS/s) that holds every channel."""
    span = max(abs(ch - center) for ch in channels) + HALF_BW
    rate = 1e6
    while span > USABLE_BAND * rate / 2:
        rate += LORA_RATE
    return rate


class FrameLogger(gr.sync_block):
    """Groups the payload bytes of crc_verif into frames, with the frame_info tags."""

    def __init__(self, sf, freq, out_file):
        gr.sync_block.__init__(self, name="lora_frame_logger_sf%d" % sf,
                               in_sig=[np.uint8], out_sig=None)
        self.sf = sf
        self.freq = freq
        self.out = out_file
        self.buf = bytearray()
        self.expected = None
        self.crc = "?"

    def _flush(self):
        if self.buf:
            line = "SDR t=%.3f sf=%d freq=%d crc=%s len=%d phy=%s" % (
                time.time(), self.sf, self.freq, self.crc, len(self.buf), self.buf.hex())
            print(line, flush=True)
            if self.out:
                self.out.write(line + "\n")
                self.out.flush()
        self.buf = bytearray()
        self.expected = None
        self.crc = "?"

    def work(self, input_items, output_items):
        data = input_items[0]
        start = self.nitems_read(0)
        tags = {}
        for tag in self.get_tags_in_window(0, 0, len(data)):
            if pmt.symbol_to_string(tag.key) == "frame_info":
                tags[tag.offset - start] = tag.value

        for i, byte in enumerate(data):
            if i in tags:
                # a new frame starts : the previous one is complete (or truncated)
                self._flush()
                info = tags[i]
                pay_len = pmt.dict_ref(info, pmt.intern("pay_len"), pmt.PMT_NIL)
                crc_valid = pmt.dict_ref(info, pmt.intern("crc_valid"), pmt.PMT_NIL)
                if pmt.is_integer(pay_len):
                    self.expected = pmt.to_long(pay_len)
                if pmt.is_bool(crc_valid):
                    self.crc = "1" if pmt.to_bool(crc_valid) else "0"
            self.buf.append(int(byte))
            if self.expected is not None and len(self.buf) >= self.expected:
                self._flush()
        return len(data)


class RealtimeProbe(gr.sync_block):
    """Counts the samples of one channel : share of real time the flowgraph keeps up with.

    When the PC is too slow for the decoders, the SDR drops samples (UHD prints
    'O') and the frames are cut : nothing is decoded. This probe says it.
    """

    def __init__(self, rate, period=10.0):
        gr.sync_block.__init__(self, name="realtime_probe", in_sig=[np.complex64], out_sig=None)
        self.rate = rate
        self.period = period
        self.count = 0
        self.t0 = None
        self.reported = False

    def work(self, input_items, output_items):
        n = len(input_items[0])
        now = time.time()
        if self.t0 is None:
            self.t0 = now       # the window starts after this first chunk
            return n
        self.count += n
        dt = now - self.t0
        if dt >= self.period:
            ratio = self.count / (dt * self.rate)
            if ratio < 0.95:
                print("SDR WARNING: only %.0f %% of real time processed : samples are lost and "
                      "frames cut. Use fewer decoders (--sf 9, --channels ...)" % (100 * ratio), flush=True)
            elif not self.reported:
                print("SDR keeps up with real time (%.0f %%)" % (100 * ratio), flush=True)
            self.reported = True
            self.count = 0
            self.t0 = now
        return n


class LoraRx(gr.top_block):
    def __init__(self, a, out_file):
        gr.top_block.__init__(self, "Thingsat LoRa RX")

        if a.samp_rate % LORA_RATE:
            sys.exit("--samp-rate must be a multiple of %d" % LORA_RATE)
        decim = int(a.samp_rate // LORA_RATE)
        span = max(abs(ch - a.center) for ch in a.channels) + HALF_BW
        if span > a.samp_rate / 2:
            sys.exit("--samp-rate %.0f too low for these channels (more than %.0f needed)"
                     % (a.samp_rate, 2 * span))

        if a.file:
            src = blocks.file_source(gr.sizeof_gr_complex, a.file, False)
            thr = blocks.throttle(gr.sizeof_gr_complex, a.samp_rate, True)
            self.connect(src, thr)
            head = thr
        elif a.args.startswith("uhd"):
            # USRP (NI USRP-2900 / Ettus B200 ...) through the GNU Radio UHD blocks
            try:
                from gnuradio import uhd
            except ImportError as e:
                sys.exit("gr-uhd can not be loaded (%s): conda install -c conda-forge gnuradio-uhd" % e)
            src = uhd.usrp_source(a.args[3:].lstrip(","),
                                  uhd.stream_args(cpu_format="fc32", channels=[0]))
            src.set_samp_rate(a.samp_rate)
            # centre out of the channels : the SDR DC spike / LO leakage stays out of them
            src.set_center_freq(a.center / (1.0 + a.ppm * 1e-6), 0)
            src.set_gain(a.gain, 0)
            src.set_antenna(a.antenna, 0)
            head = src
            if a.record:
                self.connect(src, blocks.file_sink(gr.sizeof_gr_complex, a.record, False))
        else:
            # HackRF, LimeSDR, bladeRF, PlutoSDR ... through gr-osmosdr
            try:
                import osmosdr
            except ImportError as e:
                sys.exit("gr-osmosdr can not be loaded (%s): conda install -c conda-forge gnuradio-osmosdr" % e)
            src = osmosdr.source(args=a.args)
            src.set_sample_rate(a.samp_rate)
            # centre out of the channels : the SDR DC spike / LO leakage stays out of them
            src.set_center_freq(a.center, 0)
            src.set_freq_corr(a.ppm, 0)
            src.set_gain_mode(False, 0)
            src.set_gain(a.gain, 0)
            src.set_bandwidth(0, 0)
            head = src
            if a.record:
                self.connect(src, blocks.file_sink(gr.sizeof_gr_complex, a.record, False))

        # Every block is kept referenced by the top block : a Python block
        # (FrameLogger) that is garbage collected while the flowgraph runs
        # makes GNU Radio crash (segmentation fault).
        self.src = src
        self.head = head
        self.chans = []
        self.decoders = []

        # each channel brought to 0 Hz and decimated to LORA_RATE, then one
        # decoder per spreading factor
        taps = firdes.low_pass(1.0, a.samp_rate, 80e3, 40e3)
        for freq in a.channels:
            chan = filter.freq_xlating_fir_filter_ccf(decim, taps, freq - a.center, a.samp_rate)
            self.connect(head, chan)
            self.chans.append(chan)
            for sf in a.sf:
                rx = lora_sdr.lora_sdr_lora_rx(
                    center_freq=int(freq), bw=LORA_BW, cr=1, has_crc=True,
                    impl_head=False, pay_len=255, samp_rate=LORA_RATE, sf=sf,
                    sync_word=[a.sync_word], soft_decoding=True, ldro_mode=2,
                    print_rx=[a.verbose, a.verbose])
                logger = FrameLogger(sf, int(freq), out_file)
                self.decoders.append((rx, logger))
                self.connect(chan, rx, logger)

        # real-time check on the first channel (every channel runs at the same rate)
        self.probe = RealtimeProbe(LORA_RATE)
        self.connect(self.chans[0], self.probe)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--channels", default="plan",
                   help="channels to listen to: 'plan' (the 8 channels of the flight plan, "
                        "867.1 to 868.5 MHz) or a list in Hz or MHz, e.g. 868.1,868.3")
    p.add_argument("--freq", type=float, help="listen to this channel only (Hz), e.g. 869525000")
    p.add_argument("--center", type=float, help="SDR centre frequency (Hz), computed by default")
    p.add_argument("--sf", default="9,10", help="spreading factors to decode, e.g. 9,10")
    p.add_argument("--args", default="", help="device: uhd[,type=b200,...] (USRP, gr-uhd) or a gr-osmosdr string (hackrf=0, soapy=0,driver=plutosdr ...)")
    p.add_argument("--antenna", default="RX2", help="USRP RX port: RX2 or TX/RX")
    p.add_argument("--samp-rate", type=float,
                   help="SDR sample rate, multiple of 250 kHz (computed by default: "
                        "2 MS/s for the plan, 1 MS/s for one channel)")
    p.add_argument("--offset", type=float, default=250e3,
                   help="one channel only: SDR tuned this far below the channel (Hz)")
    p.add_argument("--gain", type=float, default=30, help="RF gain (dB)")
    p.add_argument("--ppm", type=float, default=0, help="SDR frequency correction (ppm)")
    p.add_argument("--file", help="decode a recorded IQ file (complex64) instead of the SDR")
    p.add_argument("--record", help="also record the raw IQ (complex64) to this file")
    p.add_argument("--out", default="sdr_rx.txt", help="frames are appended to this file")
    p.add_argument("--sync-word", type=lambda v: int(v, 0), default=LORAWAN_SYNC_WORD,
                   help="LoRa sync word: 0x34 (LoRaWAN, default), 0x12 for the APRS AX.25 beacon (TinyGS)")
    p.add_argument("--verbose", action="store_true", help="also print the gr-lora_sdr header/payload messages")
    a = p.parse_args()
    a.sf = [int(s) for s in a.sf.split(",")]
    a.channels = [int(a.freq)] if a.freq else parse_channels(a.channels)
    if a.center is None:
        a.center = pick_center(a.channels, a.offset)
    if a.samp_rate is None:
        a.samp_rate = pick_samp_rate(a.channels, a.center)

    with open(a.out, "a") as out_file:
        tb = LoraRx(a, out_file)
        print("RX %d channel(s) %s MHz, SF%s, sync word 0x%02x, %d decoders -> %s (Ctrl+C to stop)" % (
            len(a.channels), ",".join("%.3f" % (f / 1e6) for f in a.channels),
            ",".join(map(str, a.sf)), a.sync_word, len(a.channels) * len(a.sf), a.out), flush=True)
        print("SDR centre %.3f MHz, %.2f MS/s" % (a.center / 1e6, a.samp_rate / 1e6), flush=True)
        tb.start()
        try:
            tb.wait()
        except KeyboardInterrupt:
            pass
        tb.stop()
        tb.wait()


if __name__ == "__main__":
    main()
