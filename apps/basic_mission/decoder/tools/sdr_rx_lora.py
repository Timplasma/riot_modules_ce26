#!/usr/bin/env python3
"""
LoRa receiver for the ground test of TELEMETRY v2 / STAT v2 (GNU Radio 3.10 + gr-lora_sdr).

One SDR channel, one LoRa decoder per spreading factor (SF9 for TELEMETRY v2,
SF10 for STAT v2 by default). Every decoded frame is printed and appended to a
file as one line:

    SDR t=<unix time> sf=<sf> freq=<Hz> crc=<1|0|?> len=<n> phy=<hex>

The PHYPayload (hex) is the LoRaWAN frame : decode it with decode_frame.js
--phy, or compare it with the board console with ota_kpi.js.

Examples:
    # live, USRP (NI USRP-2900 / B200) through gr-uhd : antenna on the RX2 port
    python3 sdr_rx_lora.py --freq 869525000 --args "uhd,type=b200" --gain 30
    # live, HackRF / LimeSDR / bladeRF / Pluto through gr-osmosdr
    python3 sdr_rx_lora.py --freq 869525000 --args "hackrf=0" --samp-rate 2e6 --gain 20
    python3 sdr_rx_lora.py --freq 869525000 --args "soapy=0,driver=plutosdr" --gain 40

    # record the raw IQ too (to replay it later)
    python3 sdr_rx_lora.py --freq 869525000 --args "hackrf=0" --record iq.cf32

    # offline, from a recorded IQ file (complex64, same --samp-rate / --offset)
    python3 sdr_rx_lora.py --freq 869525000 --file iq.cf32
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


class LoraRx(gr.top_block):
    def __init__(self, a, out_file):
        gr.top_block.__init__(self, "Thingsat LoRa RX")

        if a.samp_rate % LORA_RATE:
            sys.exit("--samp-rate must be a multiple of %d" % LORA_RATE)
        decim = int(a.samp_rate // LORA_RATE)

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
            # tuned beside the channel : the SDR DC spike / LO leakage stays out of it
            src.set_center_freq((a.freq - a.offset) / (1.0 + a.ppm * 1e-6), 0)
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
            # tuned beside the channel : the SDR DC spike / LO leakage stays out of it
            src.set_center_freq(a.freq - a.offset, 0)
            src.set_freq_corr(a.ppm, 0)
            src.set_gain_mode(False, 0)
            src.set_gain(a.gain, 0)
            src.set_bandwidth(0, 0)
            head = src
            if a.record:
                self.connect(src, blocks.file_sink(gr.sizeof_gr_complex, a.record, False))

        # bring the LoRa channel to 0 Hz and decimate to LORA_RATE
        taps = firdes.low_pass(1.0, a.samp_rate, 80e3, 40e3)
        chan = filter.freq_xlating_fir_filter_ccf(decim, taps, a.offset, a.samp_rate)
        self.connect(head, chan)

        # Every block is kept referenced by the top block : a Python block
        # (FrameLogger) that is garbage collected while the flowgraph runs
        # makes GNU Radio crash (segmentation fault).
        self.src = src
        self.head = head
        self.chan = chan
        self.decoders = []
        for sf in a.sf:
            rx = lora_sdr.lora_sdr_lora_rx(
                center_freq=int(a.freq), bw=LORA_BW, cr=1, has_crc=True,
                impl_head=False, pay_len=255, samp_rate=LORA_RATE, sf=sf,
                sync_word=[LORAWAN_SYNC_WORD], soft_decoding=True, ldro_mode=2,
                print_rx=[a.verbose, a.verbose])
            logger = FrameLogger(sf, int(a.freq), out_file)
            self.decoders.append((rx, logger))
            self.connect(chan, rx, logger)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--freq", type=float, default=869525000, help="LoRa channel (Hz)")
    p.add_argument("--sf", default="9,10", help="spreading factors to decode, e.g. 9,10")
    p.add_argument("--args", default="", help="device: uhd[,type=b200,...] (USRP, gr-uhd) or a gr-osmosdr string (hackrf=0, soapy=0,driver=plutosdr ...)")
    p.add_argument("--antenna", default="RX2", help="USRP RX port: RX2 or TX/RX")
    p.add_argument("--samp-rate", type=float, default=1e6, help="SDR sample rate, multiple of 250 kHz")
    p.add_argument("--offset", type=float, default=250e3, help="SDR tuned this far below the channel (Hz)")
    p.add_argument("--gain", type=float, default=30, help="RF gain (dB)")
    p.add_argument("--ppm", type=float, default=0, help="SDR frequency correction (ppm)")
    p.add_argument("--file", help="decode a recorded IQ file (complex64) instead of the SDR")
    p.add_argument("--record", help="also record the raw IQ (complex64) to this file")
    p.add_argument("--out", default="sdr_rx.txt", help="frames are appended to this file")
    p.add_argument("--verbose", action="store_true", help="also print the gr-lora_sdr header/payload messages")
    a = p.parse_args()
    a.sf = [int(s) for s in a.sf.split(",")]

    with open(a.out, "a") as out_file:
        tb = LoraRx(a, out_file)
        print("RX %.3f MHz SF%s sync word 0x%02x -> %s (Ctrl+C to stop)" % (
            a.freq / 1e6, ",".join(map(str, a.sf)), LORAWAN_SYNC_WORD, a.out), flush=True)
        tb.start()
        try:
            tb.wait()
        except KeyboardInterrupt:
            pass
        tb.stop()
        tb.wait()


if __name__ == "__main__":
    main()
