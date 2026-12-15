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

function main() {
	const nwkskey = key('--nwkskey');
	const appskey = key('--appskey');
	const verbose = process.argv.includes('--verbose');
	const decodeUp = loadDecoder();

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
	const rx = [];
	for (const line of fs.readFileSync(arg('--sdr'), 'utf8').split(/\r?\n/)) {
		const m = SDR_RE.exec(line);
		if (m) {
			rx.push({ t: parseFloat(m[1]), sf: parseInt(m[2], 10), freq: parseInt(m[3], 10),
				crc: m[4], phy: m[6].toLowerCase() });
		}
	}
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
		console.log(`\nTime on air ${(airMs / 1000).toFixed(1)} s over ${(spanS / 60).toFixed(1)} min : duty cycle ${(100 * airMs / 1000 / spanS).toFixed(2)} %`);
	}

	if (verbose) {
		for (const { r, p } of corrupted) {
			console.log(`CORRUPTED sf=${r.sf} fcnt=${p.fcnt} mic=${p.mic_ok ? 'OK' : 'KO'} crc=${r.crc} phy=${r.phy}`);
		}
		for (const s of win.filter((x) => !x.rx.length)) {
			console.log(`LOST ${s.type} fcnt=${s.fcnt} sf=${s.sf}${s.freq ? ' freq=' + s.freq : ''}`);
		}
	}

	console.log(`\nRESULT : ${pass ? 'PASS' : 'FAIL'}`);
	process.exit(pass ? 0 : 2);
}

main();
