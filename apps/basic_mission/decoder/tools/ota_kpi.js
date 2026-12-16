#!/usr/bin/env node
/*
 * Over-the-air test KPIs : compares the frames SENT by the board (console log,
 * "TLMV2 ..." / "STATV2 ..." lines of tests/test_telemetry_v2) with the frames
 * RECEIVED by the SDR ("SDR ..." lines of sdr_rx_lora.py).
 *
 *   node ota_kpi.js --board board.txt --sdr sdr_rx.txt \
 *        --nwkskey <hex> --appskey <hex> [--all] [--verbose]
 *
 * By default only the frames sent while the SDR was listening are counted
 * (from the first to the last frame received). --all counts every sent frame.
 *
 * Without --board (receiving station only, no console on the board), the
 * losses are found from the gaps of the frame counter (FCnt + 1 per frame):
 *
 *   node ota_kpi.js --sdr sdr_rx.txt --nwkskey <hex> --appskey <hex> [--verbose]
 *
 * When the board hops over the 8 channels of the plan, the PER is also given
 * per channel and the duty cycle per sub-band (EU868 limits).
 *
 * Exit code : 0 if every KPI passes, 2 otherwise.
 */

'use strict';

const fs = require('fs');
const { parsePhy, loadDecoder } = require('./decode_frame.js');

const BOARD_RE = /(TLMV2|STATV2) devaddr=([0-9a-f]+) fcnt=(\d+) fport=(\d+) sf=(\d+) frm=([0-9a-f]*) phy=([0-9a-f]+)(?: freq=(\d+))?/i;
const SDR_RE = /SDR t=([\d.]+) sf=(\d+) freq=(\d+) crc=([01?]) len=(\d+) phy=([0-9a-f]*)/i;

// Thresholds of the bench test (short distance, good SNR)
const PER_MAX = 0.01;

function arg(name) {
	const i = process.argv.indexOf(name);
	return i > 0 ? process.argv[i + 1] : undefined;
}

function key(name) {
	const h = arg(name);
	if (!h) {
		console.error(`missing ${name}`);
		process.exit(1);
	}
	return Buffer.from(h, 'hex');
}

// LoRa time on air (Semtech AN1200.13), BW 125 kHz, CR 4/5, explicit header, CRC on
function timeOnAirMs(sf, len, preamble = 8) {
	const tsym = (2 ** sf) / 125;
	const de = sf >= 11 ? 1 : 0;
	const n = 8 + Math.max(Math.ceil((8 * len - 4 * sf + 28 + 16) / (4 * (sf - 2 * de))) * 5, 0);
	return (preamble + 4.25 + n) * tsym;
}

function pct(a, b) {
	return b ? (100 * a / b).toFixed(1) + ' %' : 'n/a';
}

// LoRaWAN EU868 sub-bands (ETSI EN 300 220) and their duty-cycle limit
const SUBBANDS = [
	{ name: 'g  863.0-868.0 ', lo: 863.0e6, hi: 868.0e6, max: 0.01 },
	{ name: 'g1 868.0-868.6 ', lo: 868.0e6, hi: 868.6e6, max: 0.01 },
	{ name: 'g2 868.7-869.2 ', lo: 868.7e6, hi: 869.2e6, max: 0.001 },
	{ name: 'g3 869.4-869.65', lo: 869.4e6, hi: 869.65e6, max: 0.10 },
	{ name: 'g4 869.7-870.0 ', lo: 869.7e6, hi: 870.0e6, max: 0.01 },
];
// Duty cycle judged only over a long enough test (shown otherwise)
const DUTY_MIN_SPAN_S = 300;

/*
 * Duty cycle per sub-band. frames : [{ freq (Hz), toaMs }] in the order they
 * were sent, spanS : time from the first to the last one. The last frame is not
 * counted (the observation ends when it starts). lowerBound : some frames
 * could not be counted (their channel is unknown), the values are minimums.
 * Returns false when a limit is exceeded over a long enough test.
 */
function dutyCycle(frames, spanS, lowerBound) {
	if (frames.length < 2 || !(spanS > 0)) return true;
	const air = new Map();
	for (const f of frames.slice(0, -1)) {
		const b = SUBBANDS.find((x) => f.freq >= x.lo && f.freq < x.hi);
		const name = b ? b.name : `out of the sub-bands (${(f.freq / 1e6).toFixed(3)} MHz)`;
		air.set(name, { b, ms: ((air.get(name) || {}).ms || 0) + f.toaMs });
	}
	const judged = spanS >= DUTY_MIN_SPAN_S;
	console.log(`\nDuty cycle per sub-band over ${(spanS / 60).toFixed(1)} min` +
		(judged ? '' : ` (test shorter than ${DUTY_MIN_SPAN_S / 60} min : not judged)`) + ' :');
	let ok = true;
	const rows = [...air.entries()].sort((x, y) => (x[1].b ? x[1].b.lo : Infinity) - (y[1].b ? y[1].b.lo : Infinity));
	for (const [name, { b, ms }] of rows) {
		const dc = ms / 1000 / spanS;
		const within = b !== undefined && dc <= b.max;
		console.log(`  ${name} MHz : ${lowerBound ? '>= ' : ''}${(100 * dc).toFixed(2)} %` +
			(b ? `  (limit ${100 * b.max} %)` : '') + (judged ? (within ? '  OK' : '  KO') : ''));
		if (judged && !within) ok = false;
	}
	return ok;
}

function readSdr(file) {
	if (!file) {
		console.error('missing --sdr');
		process.exit(1);
	}
	const rx = [];
	for (const line of fs.readFileSync(file, 'utf8').split(/\r?\n/)) {
		const m = SDR_RE.exec(line);
		if (m) {
			rx.push({ t: parseFloat(m[1]), sf: parseInt(m[2], 10), freq: parseInt(m[3], 10),
				crc: m[4], phy: m[6].toLowerCase() });
		}
	}
	return rx;
}

const TYPE_NAMES = { 7: 'TLMV2', 8: 'STATV2', 5: 'TLMV1', 6: 'STATV1' };

/*
 * Receiving station only : the board console is not available.
 * Every frame increments the FCnt by one, so a missing FCnt is a lost frame.
 * A board reset (FCnt going back) starts a new session.
 */
function rxOnly(rx, nwkskey, appskey, decodeUp, verbose) {
	const frames = rx.map((r) => {
		let p = null;
		try {
			p = parsePhy(Buffer.from(r.phy, 'hex'), nwkskey, appskey);
		} catch (e) {
			p = null;
		}
		return { r, p };
	});

	// our device : the DevAddr of the frames whose MIC is valid with the keys
	const counts = new Map();
	for (const f of frames.filter((x) => x.p && x.p.mic_ok)) {
		counts.set(f.p.devaddr, (counts.get(f.p.devaddr) || 0) + 1);
	}
	if (!counts.size) {
		console.error(`${rx.length} frame(s) received, none with a valid MIC : wrong keys, or nothing received from the board`);
		process.exit(2);
	}
	const devaddr = [...counts.entries()].sort((a, b) => b[1] - a[1])[0][0];

	const ours = [];
	const seen = new Set();
	const cls = { corrupted: 0, passedCrc: 0, foreign: 0, crcKo: 0, decodeKo: 0, dup: 0 };
	for (const f of frames) {
		if (f.r.crc === '0') cls.crcKo++;
		if (f.p && f.p.mic_ok && f.p.devaddr === devaddr) {
			if (seen.has(f.r.phy)) {
				cls.dup++;
				continue;
			}
			seen.add(f.r.phy);
			const d = decodeUp([...f.p.frm], f.p.fport);
			if (d.error) cls.decodeKo++;
			ours.push({ ...f, d });
		} else if (f.p && f.p.devaddr === devaddr) {
			cls.corrupted++;
			if (f.r.crc !== '0') cls.passedCrc++;
		} else {
			cls.foreign++;
		}
	}

	// sessions (a reset of the board restarts the FCnt)
	const sessions = [];
	let cur = null;
	for (const f of ours) {
		if (!cur || f.p.fcnt <= cur[cur.length - 1].p.fcnt) {
			cur = [];
			sessions.push(cur);
		}
		cur.push(f);
	}

	// type of a lost frame : from the FCnt pattern, when every received frame follows it
	// (tests/test_telemetry_v2 : STAT v2 when FCnt % 3 == 2, TELEMETRY v2 otherwise ;
	// the TELEMETRY v2 sent at once after the passivation may take a STAT v2 slot)
	const patternOk = ours.every((f) => (f.p.fcnt % 3 === 2 ? (f.p.fport === 8 || f.p.fport === 7) : f.p.fport === 7));
	const lostType = (fcnt) => (patternOk ? (fcnt % 3 === 2 ? 8 : 7) : null);

	const perType = new Map();
	const lost = [];
	let expected = 0;
	let maxBurst = 0;
	for (const s of sessions) {
		const first = s[0].p.fcnt;
		const last = s[s.length - 1].p.fcnt;
		const got = new Set(s.map((f) => f.p.fcnt));
		expected += last - first + 1;
		let run = 0;
		for (let c = first; c <= last; c++) {
			if (got.has(c)) {
				run = 0;
				continue;
			}
			run++;
			maxBurst = Math.max(maxBurst, run);
			lost.push({ fcnt: c, fport: lostType(c) });
		}
	}
	for (const f of ours) {
		const t = perType.get(f.p.fport) || { rx: 0, lost: 0, sf: f.r.sf, len: f.r.phy.length / 2 };
		t.rx++;
		perType.set(f.p.fport, t);
	}
	for (const l of lost.filter((x) => x.fport !== null)) {
		const t = perType.get(l.fport);
		if (t) t.lost++;
	}

	console.log(`Receiver only (no board console) : DevAddr ${devaddr.toString(16).padStart(8, '0')}, ` +
		`${sessions.length} session(s), FCnt ${sessions.map((s) => `${s[0].p.fcnt}..${s[s.length - 1].p.fcnt}`).join(', ')}`);
	console.log(`SDR   : ${rx.length} frame(s) decoded, ${ours.length} of ours with a valid MIC, ` +
		`${cls.corrupted} ours but corrupted, ${cls.foreign} foreign/noise, ${cls.crcKo} PHY CRC KO, ${cls.dup} duplicate(s)`);
	console.log('');

	let pass = true;
	for (const [fport, t] of [...perType.entries()].sort((a, b) => a[0] - b[0])) {
		const name = TYPE_NAMES[fport] || `FPort${fport}`;
		const lostTxt = patternOk ? `lost ${String(t.lost).padStart(4)}  PER ${pct(t.lost, t.rx + t.lost).padStart(7)}` : 'lost    ?';
		const per = patternOk ? t.lost / (t.rx + t.lost) : 0;
		console.log(`${name.padEnd(6)} SF${t.sf}  PHY ${String(t.len).padStart(3)} o  ToA ${timeOnAirMs(t.sf, t.len).toFixed(0)} ms` +
			`  received ${String(t.rx).padStart(4)}  ${lostTxt}${patternOk ? (per <= PER_MAX ? '  OK' : '  KO') : ''}`);
		if (per > PER_MAX) pass = false;
	}
	const perAll = expected ? lost.length / expected : 0;
	console.log(`ALL    expected ${expected} (FCnt gaps)  received ${ours.length}  lost ${lost.length}  PER ${pct(lost.length, expected)}` +
		`  max lost in a row ${maxBurst}  ${perAll <= PER_MAX ? 'OK' : 'KO'}`);
	if (perAll > PER_MAX) pass = false;
	console.log('  (frames sent before the first or after the last frame received can not be seen without the board console)');

	// ---- per channel, when the board hops : the channel of a lost frame is known
	// when every received frame follows channel = f(FCnt % HOP_N)
	// (tests/test_telemetry_v2 : channel index = FCnt % 8)
	const HOP_N = 8;
	const hop = new Map();
	let hopOk = true;
	for (const f of ours) {
		const k = f.p.fcnt % HOP_N;
		if (hop.has(k) && hop.get(k) !== f.r.freq) hopOk = false;
		hop.set(k, f.r.freq);
	}
	const freqOf = (fcnt) => (hopOk ? hop.get(fcnt % HOP_N) : undefined);
	const chFreqs = [...new Set(ours.map((f) => f.r.freq))].sort((a, b) => a - b);
	if (chFreqs.length > 1) {
		console.log(`\nPer channel${hopOk ? '' : ' (channel of the lost frames unknown : it does not follow the FCnt)'} :`);
		for (const fr of chFreqs) {
			const rxN = ours.filter((f) => f.r.freq === fr).length;
			const lostN = lost.filter((l) => freqOf(l.fcnt) === fr).length;
			console.log(`  ${(fr / 1e6).toFixed(3)} MHz : received ${String(rxN).padStart(4)}` +
				(hopOk ? `  lost ${String(lostN).padStart(4)}  PER ${pct(lostN, rxN + lostN)}` : ''));
		}
	}

	console.log('');
	const check = (label, ok) => {
		console.log(`${ok ? 'OK' : 'KO'}  ${label}`);
		if (!ok) pass = false;
	};
	check(`every frame of ours decoded without error (${cls.decodeKo} KO)`, cls.decodeKo === 0);
	check(`no corrupted frame passes the PHY CRC (${cls.passedCrc})`, cls.passedCrc === 0);
	if (cls.corrupted - cls.passedCrc) {
		console.log(`    (${cls.corrupted - cls.passedCrc} corrupted frame(s) dropped by the PHY CRC : counted as lost)`);
	}

	const ts = ours.map((f) => f.r.t);
	const spanS = Math.max(...ts) - Math.min(...ts);
	if (ours.length > 1 && spanS > 0 && expected > sessions.length) {
		const airMs = ours.reduce((acc, f) => acc + timeOnAirMs(f.r.sf, f.r.phy.length / 2), 0);
		console.log(`\nInterval between frames ${(spanS / (expected - sessions.length)).toFixed(1)} s on average, ` +
			`total duty cycle >= ${(100 * airMs / 1000 / spanS).toFixed(2)} % over ${(spanS / 60).toFixed(1)} min`);

		// every frame sent between the first and the last one received, lost ones
		// included when their type and channel are known
		const byFcnt = new Map(ours.map((f) => [`${sessions.findIndex((s) => s.includes(f))}:${f.p.fcnt}`, f]));
		const sentFrames = [];
		let partial = false;
		sessions.forEach((s, si) => {
			for (let c = s[0].p.fcnt; c <= s[s.length - 1].p.fcnt; c++) {
				const f = byFcnt.get(`${si}:${c}`);
				if (f) {
					sentFrames.push({ freq: f.r.freq, toaMs: timeOnAirMs(f.r.sf, f.r.phy.length / 2) });
					continue;
				}
				const t = perType.get(lostType(c));
				const fr = freqOf(c);
				if (t && fr) {
					sentFrames.push({ freq: fr, toaMs: timeOnAirMs(t.sf, t.len) });
				} else {
					partial = true;
				}
			}
		});
		if (!dutyCycle(sentFrames, spanS, partial)) pass = false;
	}

	if (verbose) {
		console.log('');
		for (const f of ours) {
			const d = f.d;
			const extra = d.payload_type === 'telemetry_v2'
				? `alt=${d.altitude} m phase=${d.flight_phase_name} p=${d.pressure_hpa} hPa`
				: `lat=${d.latitude} lon=${d.longitude} alt=${d.altitude} m`;
			console.log(`RX   FCnt ${String(f.p.fcnt).padStart(5)} ${(TYPE_NAMES[f.p.fport] || f.p.fport).toString().padEnd(6)} SF${f.r.sf} ${extra}`);
		}
		for (const l of lost) {
			console.log(`LOST FCnt ${String(l.fcnt).padStart(5)} ${l.fport ? TYPE_NAMES[l.fport] : ''}`);
		}
	}

	console.log(`\nRESULT : ${pass ? 'PASS' : 'FAIL'}`);
	process.exit(pass ? 0 : 2);
}

function main() {
	const nwkskey = key('--nwkskey');
	const appskey = key('--appskey');
	const verbose = process.argv.includes('--verbose');
	const decodeUp = loadDecoder();

	if (arg('--board') === undefined) {
		rxOnly(readSdr(arg('--sdr')), nwkskey, appskey, decodeUp, verbose);
		return;
	}

	// ---- frames sent by the board
	const sent = [];
	for (const line of fs.readFileSync(arg('--board'), 'utf8').split(/\r?\n/)) {
		const m = BOARD_RE.exec(line);
		if (m) {
			sent.push({
				type: m[1].toUpperCase(), devaddr: parseInt(m[2], 16), fcnt: parseInt(m[3], 10),
				fport: parseInt(m[4], 10), sf: parseInt(m[5], 10), frm: m[6], phy: m[7].toLowerCase(),
				freq: m[8] ? parseInt(m[8], 10) : null, rx: [],
			});
		}
	}
	const ourDevaddrs = new Set(sent.map((s) => s.devaddr));

	// ---- frames received by the SDR
	const rx = readSdr(arg('--sdr'));
	if (!sent.length || !rx.length) {
		console.error(`${sent.length} frame(s) sent, ${rx.length} frame(s) received : nothing to compare`);
		process.exit(2);
	}

	// ---- match every received frame
	const byPhy = new Map(sent.map((s, i) => [s.phy, i]));
	const cls = { exact: 0, corrupted: 0, passedCrc: 0, undetected: 0, foreign: 0, crcKo: 0, micKo: 0, decodeKo: 0, dup: 0 };
	const corrupted = [];
	for (const r of rx) {
		if (r.crc === '0') cls.crcKo++;
		const i = byPhy.get(r.phy);
		if (i !== undefined) {
			if (sent[i].rx.length) cls.dup++;
			sent[i].rx.push(r);
			cls.exact++;
			continue;
		}
		let p = null;
		try {
			p = parsePhy(Buffer.from(r.phy, 'hex'), nwkskey, appskey);
		} catch (e) {
			p = null;
		}
		if (p && ourDevaddrs.has(p.devaddr)) {
			// lost if the PHY CRC caught it ; an integrity error if it passed the CRC
			cls.corrupted++;
			if (r.crc !== '0') {
				cls.passedCrc++;
				if (p.mic_ok) cls.undetected++;
			}
			corrupted.push({ r, p });
		} else {
			cls.foreign++;
		}
	}

	// ---- check the content of the frames received bit-exact (decrypt + decode)
	for (const s of sent.filter((x) => x.rx.length)) {
		const p = parsePhy(Buffer.from(s.phy, 'hex'), nwkskey, appskey);
		if (!p.mic_ok) cls.micKo++;
		const d = decodeUp([...p.frm], p.fport);
		if (d.error || p.frm.toString('hex') !== s.frm) {
			cls.decodeKo++;
			if (verbose) console.log(`DECODE KO fcnt=${s.fcnt} ${d.error || 'frm differs'}`);
		}
	}

	// ---- window : frames sent while the SDR was listening
	const got = sent.map((s, i) => (s.rx.length ? i : -1)).filter((i) => i >= 0);
	const first = process.argv.includes('--all') || !got.length ? 0 : got[0];
	const last = process.argv.includes('--all') || !got.length ? sent.length - 1 : got[got.length - 1];
	const win = sent.slice(first, last + 1);

	console.log(`Board : ${sent.length} frame(s) sent, window ${win.length} (fcnt ${win[0].fcnt} .. ${win[win.length - 1].fcnt})`);
	console.log(`SDR   : ${rx.length} frame(s) decoded, ${cls.exact} bit-exact, ${cls.corrupted} ours but corrupted, ` +
		`${cls.foreign} foreign/noise, ${cls.crcKo} PHY CRC KO, ${cls.dup} duplicate(s)`);
	console.log('');

	// ---- KPIs per frame type and per SF
	let pass = true;
	const rows = [];
	for (const type of ['TLMV2', 'STATV2']) {
		const w = win.filter((s) => s.type === type);
		if (!w.length) continue;
		const ok = w.filter((s) => s.rx.length).length;
		let burst = 0;
		let run = 0;
		for (const s of w) {
			run = s.rx.length ? 0 : run + 1;
			burst = Math.max(burst, run);
		}
		const per = 1 - ok / w.length;
		const toa = timeOnAirMs(w[0].sf, w[0].phy.length / 2);
		rows.push(`${type.padEnd(6)} SF${w[0].sf}  PHY ${String(w[0].phy.length / 2).padStart(3)} o  ToA ${toa.toFixed(0)} ms` +
			`  sent ${String(w.length).padStart(4)}  received ${String(ok).padStart(4)}  PER ${pct(w.length - ok, w.length).padStart(7)}` +
			`  max lost in a row ${burst}  ${per <= PER_MAX ? 'OK' : 'KO'}`);
		if (per > PER_MAX) pass = false;
	}
	console.log(rows.join('\n'));

	// ---- per frequency (when the board hops over the channels)
	const freqs = [...new Set(win.map((s) => s.freq).filter((f) => f))].sort();
	if (freqs.length > 1) {
		console.log('');
		for (const f of freqs) {
			const w = win.filter((s) => s.freq === f);
			const ok = w.filter((s) => s.rx.length).length;
			console.log(`  ${(f / 1e6).toFixed(3)} MHz : ${ok}/${w.length} received (PER ${pct(w.length - ok, w.length)})`);
		}
	}

	// ---- integrity KPIs : must be perfect
	console.log('');
	const check = (label, ok) => {
		console.log(`${ok ? 'OK' : 'KO'}  ${label}`);
		if (!ok) pass = false;
	};
	check(`MIC OK for every frame received bit-exact (${cls.micKo} KO : wrong keys ?)`, cls.micKo === 0);
	check(`decrypted + decoded content == board content (${cls.decodeKo} KO)`, cls.decodeKo === 0);
	check(`no corrupted frame passes the PHY CRC (${cls.passedCrc}, ${cls.undetected} also with a valid MIC)`,
		cls.passedCrc === 0);
	if (cls.corrupted - cls.passedCrc) {
		console.log(`    (${cls.corrupted - cls.passedCrc} corrupted frame(s) dropped by the PHY CRC : counted as lost)`);
	}

	// ---- duty cycle of the session (board side)
	const airMs = win.reduce((acc, s) => acc + timeOnAirMs(s.sf, s.phy.length / 2), 0);
	const rxT = rx.map((r) => r.t);
	const spanS = Math.max(...rxT) - Math.min(...rxT);
	if (spanS > 0) {
		console.log(`\nTime on air ${(airMs / 1000).toFixed(1)} s over ${(spanS / 60).toFixed(1)} min : total duty cycle ${(100 * airMs / 1000 / spanS).toFixed(2)} % (the limits apply per sub-band)`);
		if (win.every((s) => s.freq)) {
			const frames = win.map((s) => ({ freq: s.freq, toaMs: timeOnAirMs(s.sf, s.phy.length / 2) }));
			if (!dutyCycle(frames, spanS, false)) pass = false;
		}
	}

	if (verbose) {
		for (const { r, p } of corrupted) {
			console.log(`CORRUPTED sf=${r.sf} fcnt=${p.fcnt} mic=${p.mic_ok ? 'OK' : 'KO'} crc=${r.crc} phy=${r.phy}`);
			// where are the errors : compared with the frame sent with this FCnt
			// (a few scattered bits : noise ; a burst : a burst of interference or
			// lost samples ; errors growing to the end : clock drift)
			const s = sent.find((x) => x.fcnt === p.fcnt && x.phy.length === r.phy.length);
			if (s) {
				const a = Buffer.from(s.phy, 'hex');
				const b = Buffer.from(r.phy, 'hex');
				const bad = [];
				let bits = 0;
				for (let i = 0; i < a.length; i++) {
					let x = a[i] ^ b[i];
					if (x) bad.push(i);
					for (; x; x &= x - 1) bits++;
				}
				console.log(`          ${bits} bit error(s) in ${bad.length} of ${a.length} bytes, ` +
					`bytes ${bad.join(',')}`);
			}
		}
		for (const s of win.filter((x) => !x.rx.length)) {
			console.log(`LOST ${s.type} fcnt=${s.fcnt} sf=${s.sf}${s.freq ? ' freq=' + s.freq : ''}`);
		}
	}

	console.log(`\nRESULT : ${pass ? 'PASS' : 'FAIL'}`);
	process.exit(pass ? 0 : 2);
}

main();
