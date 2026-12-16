#!/usr/bin/env node
/*
 * Ground-side test tool for the Thingsat frames (Node.js, no dependency).
 *
 * Decodes the frames with decoder.js, the same decoder as the network server.
 *
 *   # 1. Clear FRMPayload (as printed by TELEMETRY_V2_DEBUG_PRINT=1)
 *   node decode_frame.js --fport 7 --frm <hex>
 *
 *   # 2. Encrypted PHYPayload (as transmitted on the air): checks the MIC with
 *   #    the NwkSKey and decrypts the FRMPayload with the AppSKey (ABP keys of
 *   #    endpoints_dev.inc / endpoints_prod.inc)
 *   node decode_frame.js --phy <hex> --nwkskey <hex> --appskey <hex>
 *
 *   # 3. Log file: decodes every "TLMV2 ..." / "STATV2 ... frm=... phy=..." line
 *   #    of the board console (with --nwkskey/--appskey, the PHYPayload is also
 *   #    checked against frm) and every "SDR ... phy=..." line of sdr_rx_lora.py
 *   #    (receiving station : the keys are needed to check and decrypt)
 *   node decode_frame.js --log console.txt [--nwkskey <hex> --appskey <hex>]
 *   node decode_frame.js --log sdr_rx.txt --nwkskey <hex> --appskey <hex>
 *
 * Add --json to print the full decoded object.
 */

'use strict';

const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

// ------------------------------------------------------------ decoder.js
function loadDecoder() {
	const file = path.join(__dirname, '..', 'decoder.js');
	const ctx = {};
	new Function('ctx', fs.readFileSync(file, 'utf8') + '\nctx.decodeUp = decodeUp;')(ctx);
	return ctx.decodeUp;
}

// ------------------------------------------------------------ AES / LoRaWAN
function aesEcb(key, block) {
	const c = crypto.createCipheriv('aes-128-ecb', key, null);
	c.setAutoPadding(false);
	return Buffer.concat([c.update(block), c.final()]);
}

// AES-CMAC (RFC 4493)
function cmac(key, msg) {
	const shiftLeft = (b) => {
		const out = Buffer.alloc(16);
		for (let i = 0; i < 16; i++) {
			out[i] = ((b[i] << 1) | (i < 15 ? b[i + 1] >> 7 : 0)) & 0xff;
		}
		return out;
	};
	const subkey = (b) => {
		const s = shiftLeft(b);
		if (b[0] & 0x80) {
			s[15] ^= 0x87;
		}
		return s;
	};
	const k1 = subkey(aesEcb(key, Buffer.alloc(16)));
	const k2 = subkey(k1);
	const n = Math.max(1, Math.ceil(msg.length / 16));
	const complete = msg.length > 0 && msg.length % 16 === 0;
	const last = Buffer.alloc(16);
	msg.copy(last, 0, (n - 1) * 16);
	if (complete) {
		for (let i = 0; i < 16; i++) last[i] ^= k1[i];
	} else {
		last[msg.length - (n - 1) * 16] = 0x80;
		for (let i = 0; i < 16; i++) last[i] ^= k2[i];
	}
	let x = Buffer.alloc(16);
	for (let b = 0; b < n - 1; b++) {
		const blk = msg.subarray(b * 16, b * 16 + 16);
		for (let i = 0; i < 16; i++) x[i] ^= blk[i];
		x = aesEcb(key, x);
	}
	for (let i = 0; i < 16; i++) x[i] ^= last[i];
	return aesEcb(key, x);
}

function blockHeader(first, dir, devaddr, fcnt, last) {
	const b = Buffer.alloc(16);
	b[0] = first;
	b[5] = dir;
	b.writeUInt32LE(devaddr >>> 0, 6);
	b.writeUInt32LE(fcnt >>> 0, 10);
	b[15] = last;
	return b;
}

function lorawanDecrypt(key, devaddr, fcnt, data, dir) {
	const out = Buffer.alloc(data.length);
	for (let i = 0; i < data.length; i += 16) {
		const s = aesEcb(key, blockHeader(0x01, dir, devaddr, fcnt, i / 16 + 1));
		for (let j = 0; j < 16 && i + j < data.length; j++) {
			out[i + j] = data[i + j] ^ s[j];
		}
	}
	return out;
}

function lorawanMic(key, devaddr, fcnt, msg, dir) {
	return cmac(key, Buffer.concat([blockHeader(0x49, dir, devaddr, fcnt, msg.length), msg])).subarray(0, 4);
}

// Parses a data PHYPayload : MHDR | DevAddr | FCtrl | FCnt | FOpts | FPort | FRMPayload | MIC
function parsePhy(phy, nwkskey, appskey) {
	if (phy.length < 12) {
		throw new Error('PHYPayload too short');
	}
	const mhdr = phy[0];
	const mtype = mhdr >> 5;
	const dir = (mtype === 3 || mtype === 5) ? 1 : 0; // 3/5 = downlink
	const devaddr = phy.readUInt32LE(1);
	const fctrl = phy[5];
	const fcnt = phy.readUInt16LE(6);
	const foptslen = fctrl & 0x0f;
	const idx = 8 + foptslen;
	const fport = phy.length > idx + 4 ? phy[idx] : null;
	const enc = fport === null ? Buffer.alloc(0) : phy.subarray(idx + 1, phy.length - 4);
	const mic = phy.subarray(phy.length - 4);
	const res = { mhdr, mtype, devaddr, fcnt, fport, mic: mic.toString('hex') };
	if (nwkskey) {
		const calc = lorawanMic(nwkskey, devaddr, fcnt, phy.subarray(0, phy.length - 4), dir);
		res.mic_ok = calc.equals(mic);
	}
	if (appskey && fport !== null) {
		res.frm = lorawanDecrypt(fport === 0 ? nwkskey : appskey, devaddr, fcnt, enc, dir);
	}
	return res;
}

// ------------------------------------------------------------ display
function summary(d) {
	const lines = [];
	const v = (x, unit) => (x === null || x === undefined) ? 'n/a' : `${x}${unit || ''}`;
	lines.push(`  type=${d.payload_type} fport=${d.port}${d.error ? ' ERROR=' + d.error : ''}`);
	if (d.payload_type === 'telemetry_v2') {
		lines.push(`  GNSS   fix=${d.fix} lat=${v(d.latitude)} lon=${v(d.longitude)} alt=${v(d.altitude, ' m')} sats=${d.satellites_tracked} localtime=${d.localtime}`);
		lines.push(`  FLIGHT phase=${d.flight_phase_name} event=${d.flight_event_name} elapsed=${d.flight_elapsed_s} s baro_alt=${v(d.barometric_altitude_m, ' m')} est_alt=${v(d.estimated_altitude_m, ' m')} p=${v(d.pressure_hpa, ' hPa')} t=${v(d.temperature_c, ' C')}`);
		const s = d.sensors;
		if (s && !s.error) {
			const p = s.peps;
			lines.push(`  PEPS   ${(s.status && s.status.peps) || s.peps_valid} age=${v(s.age_peps_s, ' s')} bat=${v(p.battery_bus_mv, ' mV')} ${v(p.battery_current_ma, ' mA')} ${v(p.battery_power_mw, ' mW')} shunt=${v(p.battery_shunt_uv, ' uV')} sol=${v(p.solar_bus_mv, ' mV')} ${v(p.solar_current_ma, ' mA')} ${v(p.solar_power_mw, ' mW')} t=${v(p.temperature_c, ' C')} states=${v(p.states)} err=${v(p.error_mask)}`);
			lines.push(`  BME    ${(s.status && s.status.bme) || s.bme_valid} age=${v(s.age_bme_s, ' s')} t=${v(s.bme.temperature_c, ' C')} p=${v(s.bme.pressure_hpa, ' hPa')} h=${v(s.bme.humidity_pct, ' %')}`);
			lines.push(`  IMU    ${(s.status && s.status.imu) || s.imu_valid} age=${v(s.age_imu_s, ' s')} acc=[${v(s.imu.accel_x_mg)}, ${v(s.imu.accel_y_mg)}, ${v(s.imu.accel_z_mg)}] mg gyro=[${v(s.imu.gyro_x_dps)}, ${v(s.imu.gyro_y_dps)}, ${v(s.imu.gyro_z_dps)}] deg/s`);
			lines.push(`  MCP    ${(s.status && s.status.mcp) || s.mcp_valid} age=${v(s.age_mcp_s, ' s')} t=${v(s.mcp_temperature_c, ' C')}`);
		} else if (s && s.error) {
			lines.push(`  SENSORS ERROR=${s.error}`);
		} else {
			lines.push('  SENSORS none (sensors_len=0)');
		}
	} else if (d.payload_type === 'stat_v2') {
		lines.push(`  GNSS   fix=${d.fix} lat=${v(d.latitude)} lon=${v(d.longitude)} alt=${v(d.altitude, ' m')}`);
		lines.push(`  TIME   uptime=${v(d.uptime, ' s')} localtime=${d.localtime}`);
		lines.push(`  LGW    rx=${d.rx} rx_bad_crc=${d.rx_bad_crc} rx_friends=${d.rx_friends} rx_bad_mic=${d.rx_bad_mic} tx=${d.tx} tx_repeat=${d.tx_repeat}`);
	}
	return lines.join('\n');
}

// ------------------------------------------------------------ main
function arg(name) {
	const i = process.argv.indexOf(name);
	return i > 0 ? process.argv[i + 1] : undefined;
}

function hexArg(name, len) {
	const h = arg(name);
	if (h === undefined) {
		return undefined;
	}
	const b = Buffer.from(h.replace(/[^0-9a-fA-F]/g, ''), 'hex');
	if (len && b.length !== len) {
		throw new Error(`${name} must be ${len} bytes`);
	}
	return b;
}

function main() {
	const decodeUp = loadDecoder();
	const json = process.argv.includes('--json');
	const nwkskey = hexArg('--nwkskey', 16);
	const appskey = hexArg('--appskey', 16);
	const show = (d) => console.log(json ? JSON.stringify(d, null, 1) : summary(d));
	let errors = 0;

	if (arg('--frm') !== undefined) {
		show(decodeUp([...hexArg('--frm')], parseInt(arg('--fport') || '7', 10)));
	} else if (arg('--phy') !== undefined) {
		const r = parsePhy(hexArg('--phy'), nwkskey, appskey);
		console.log(`DevAddr=${r.devaddr.toString(16).padStart(8, '0')} FCnt=${r.fcnt} FPort=${r.fport} MIC=${r.mic}` +
			(r.mic_ok === undefined ? '' : (r.mic_ok ? ' (MIC OK)' : ' (MIC KO)')));
		if (r.mic_ok === false) errors++;
		if (r.frm) {
			show(decodeUp([...r.frm], r.fport));
		} else {
			console.log('  (give --appskey to decrypt the FRMPayload)');
		}
	} else if (arg('--log') !== undefined) {
		const re = /(TLMV2|STATV2) devaddr=([0-9a-f]+) fcnt=(\d+) fport=(\d+) sf=(\d+) frm=([0-9a-f]*) phy=([0-9a-f]+)/i;
		const sdrRe = /SDR t=([\d.]+) sf=(\d+) freq=(\d+) crc=([01?]) len=(\d+) phy=([0-9a-f]+)/i;
		let count = 0;
		for (const line of fs.readFileSync(arg('--log'), 'utf8').split(/\r?\n/)) {
			const s = sdrRe.exec(line);
			if (s) {
				// frame received by the SDR (sdr_rx_lora.py) : encrypted PHYPayload
				count++;
				const t = new Date(parseFloat(s[1]) * 1000).toISOString().replace('T', ' ').slice(0, 19);
				let r = null;
				try {
					r = parsePhy(Buffer.from(s[6], 'hex'), nwkskey, appskey);
				} catch (e) {
					console.log(`#${count} SDR ${t} SF${s[2]} crc=${s[4]} : not a LoRaWAN data frame (${e.message})`);
					continue;
				}
				console.log(`#${count} SDR ${t} SF${s[2]} crc=${s[4]} DevAddr=${r.devaddr.toString(16).padStart(8, '0')} ` +
					`FCnt=${r.fcnt} FPort=${r.fport} PHY=${s[6].length / 2} o` +
					(r.mic_ok === undefined ? '' : (r.mic_ok ? ' (MIC OK)' : ' (MIC KO : other device or corrupted)')));
				if (r.mic_ok === false) {
					errors++;
				} else if (r.frm) {
					show(decodeUp([...r.frm], r.fport));
				} else {
					console.log('  (give --nwkskey and --appskey to check and decrypt)');
				}
				continue;
			}
			const m = re.exec(line);
			if (!m) continue;
			count++;
			const frm = Buffer.from(m[6], 'hex');
			console.log(`#${count} ${m[1]} DevAddr=${m[2]} FCnt=${m[3]} FPort=${m[4]} SF${m[5]} FRMPayload=${frm.length} o`);
			show(decodeUp([...frm], parseInt(m[4], 10)));
			if (nwkskey && appskey) {
				const r = parsePhy(Buffer.from(m[7], 'hex'), nwkskey, appskey);
				const same = r.frm && r.frm.equals(frm);
				console.log(`  RADIO  MIC ${r.mic_ok ? 'OK' : 'KO'} - decrypted PHYPayload ${same ? '== frm (OK)' : '!= frm (KO)'}`);
				if (!r.mic_ok || !same) errors++;
			}
		}
		console.log(`${count} frame(s) decoded${errors ? `, ${errors} error(s)` : ''}`);
	} else {
		console.log(fs.readFileSync(__filename, 'utf8').split('\n').slice(2, 20).join('\n'));
		process.exit(1);
	}
	process.exit(errors ? 2 : 0);
}

if (require.main === module) {
	main();
}

module.exports = { cmac, lorawanDecrypt, lorawanMic, parsePhy, loadDecoder, summary };
