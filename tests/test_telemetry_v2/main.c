/*
 Thingsat project : test of the TELEMETRY v2 and STAT v2 transmission
 Copyright (c) 2021-2026 UGA CSUG LIG

 Unless required by applicable law or agreed to in writing, this
 software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 CONDITIONS OF ANY KIND, either express or implied.
 */

/*
 * Every source is SIMULATED, so that the test runs without any sensor:
 *   - GNSS      : NMEA sentences (GGA, RMC, GSA, VTG) fed to parse_nmea()
 *   - BME680    : temperature, pressure, humidity from a standard atmosphere
 *   - MPU6050   : acceleration and angular rate of a swinging balloon
 *   - MCP9808   : board temperature
 *   - PEPS      : data_hub_update_peps_test() (agreed 30-byte format)
 *   - flight plan : flight_plan_update() with the simulated samples
 *
 * Simulated flight (time accelerated SIM_SPEEDUP times):
 *   ground (10 min) -> ascent at 5 m/s -> burst at SIM_BURST_ALT_M (36 km)
 *   -> descent at 10 m/s -> landed
 * SIM_DEMO=1 (Makefile) : the whole flight plan in about 3 minutes, passivation
 * at about 1 min 30 s, one frame every 15 s.
 * A TELEMETRY v2 is sent at once after the passivation (SIM_TX_ON_PASSIVATION).
 *
 * The frames are built by the mission code (telemetry.c, data_hub.c,
 * common_payload.c), encrypted (lorawan_prepare_up_dataframe) and sent by the
 * gateway with the flight spreading factors:
 *   TELEMETRY v2 (FPort 7, MISSION_TELEMETRY_SF), TELEMETRY v2, STAT v2 (FPort 8,
 *   MISSION_STAT_SF), ...
 * Each frame is also printed ("TLMV2 ..." / "STATV2 ...") to be decoded with
 * apps/basic_mission/decoder/tools/decode_frame.js
 */

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ztimer.h"

#include "lgw_cmd.h"
#include "loragw_hal.h"
#include "lorawan_mac.h"

#include "common_payload.h"
#include "data_hub.h"
#include "endpoints.h"
#include "flight_plan.h"
#include "lorawan_stat_payload.h"
#include "lorawan_telemetry_payload.h"
#include "parse_nmea.h"
#include "stat.h"
#include "telemetry.h"

#ifndef SIM_SPEEDUP
#define SIM_SPEEDUP				(10U)
#endif

/* 0 : hop over the channels of the gateway plan (as in flight).
 * Otherwise every frame is sent on this frequency (Hz), e.g. for an SDR. */
#ifndef SIM_TX_FREQ_HZ
#define SIM_TX_FREQ_HZ			(0UL)
#endif

/*
 * Sensor faults, to check the "not available" values end to end (1 = on) :
 * the MCP9808 is absent during the whole test and the MPU6050 fails during
 * 2 real minutes out of 5. The decoder must show mcp "never_received",
 * imu "error" (fields null, age growing) then "ok" again.
 */
#ifndef SIM_SENSOR_FAULTS
#define SIM_SENSOR_FAULTS		(0)
#endif

/* 1 : a TELEMETRY v2 (flight-plan status) is sent at once after the passivation */
#ifndef SIM_TX_ON_PASSIVATION
#define SIM_TX_ON_PASSIVATION	(1)
#endif

/* No frame after this time (s, 0 = no limit) : end of the demo */
#ifndef SIM_TX_DURATION_S
#define SIM_TX_DURATION_S		(0U)
#endif

/*
 * Simulated flight profile. One simulation step is SIM_STEP_SIM_S seconds of
 * flight (the sampling period of the flight plan), run every
 * SIM_STEP_SIM_S / SIM_SPEEDUP real seconds.
 */
#define SIM_STEP_SIM_S			(10U)
#define SIM_STEP_REAL_MS		((SIM_STEP_SIM_S * 1000U) / SIM_SPEEDUP)
_Static_assert(SIM_STEP_REAL_MS >= 50U, "SIM_SPEEDUP too high (200 at most)");
#define SIM_GROUND_DURATION_S	(600.0f)	/* on the ground before take-off */
#define SIM_GROUND_ALT_M		(215.0f)
#define SIM_ASCENT_RATE_M_S		(5.0f)
#ifndef SIM_BURST_ALT_M
#define SIM_BURST_ALT_M			(36000)		/* above the launch site (m) */
#endif
#define SIM_DESCENT_RATE_M_S	(10.0f)
#define SIM_GROUND_PRESSURE_HPA	(1000.0f)
#define SIM_SCALE_HEIGHT_M		(7000.0f)
#define SIM_LAT0_DEG			(6.8276f)	/* launch site */
#define SIM_LON0_DEG			(-5.2893f)
#define SIM_DRIFT_EAST_M_S		(8.0f)		/* wind drift */
#define SIM_UTC_START_S			(8U * 3600U)	/* 08:00:00 UTC */
#define SIM_DATE_DDMMYY			"101226"		/* 10 Dec 2026 */

#define M_PER_DEG_LAT			(111320.0f)
#define SIM_PI					(3.14159265f)	/* M_PI is not defined in strict C11 */

static uint32_t _fcnt = 0;
static uint32_t _counter = 0;
static uint32_t _start_s = 0;					/* start of the simulation (s) */
static volatile bool _event_frame = false;		/* frame requested by a flight event */
static uint8_t _fpayload[256];
static uint8_t _phypayload[256];

/* ------------------------------------------------------------ flight model */

static float _ascent_duration_s(void)
{
	return SIM_BURST_ALT_M / SIM_ASCENT_RATE_M_S;
}

static float _descent_duration_s(void)
{
	return SIM_BURST_ALT_M / SIM_DESCENT_RATE_M_S;
}

/* Altitude (m) and vertical speed (m/s) at the simulated time t (s) */
static float _altitude(float t, float *vz)
{
	const float t_burst = SIM_GROUND_DURATION_S + _ascent_duration_s();
	const float t_landing = t_burst + _descent_duration_s();

	if (t < SIM_GROUND_DURATION_S) {
		*vz = 0.0f;
		return SIM_GROUND_ALT_M;
	}
	if (t < t_burst) {
		*vz = SIM_ASCENT_RATE_M_S;
		return SIM_GROUND_ALT_M + (t - SIM_GROUND_DURATION_S) * SIM_ASCENT_RATE_M_S;
	}
	if (t < t_landing) {
		*vz = -SIM_DESCENT_RATE_M_S;
		return SIM_GROUND_ALT_M + SIM_BURST_ALT_M - (t - t_burst) * SIM_DESCENT_RATE_M_S;
	}
	*vz = 0.0f;
	return SIM_GROUND_ALT_M;
}

static bool _flying(float t)
{
	float vz;
	(void)_altitude(t, &vz);
	return vz != 0.0f;
}

/* Air temperature (degC) : simplified standard atmosphere */
static float _air_temperature(float h)
{
	if (h < 11000.0f) {
		return 29.0f - 6.5f * (h - SIM_GROUND_ALT_M) / 1000.0f;
	}
	if (h < 20000.0f) {
		return -41.2f;
	}
	return -41.2f + 1.0f * (h - 20000.0f) / 1000.0f;
}

/* ------------------------------------------------------------ GNSS (NMEA) */

static void _feed_nmea(const char *body)
{
	uint8_t cs = 0;
	for (const char *p = body; *p != '\0'; p++) {
		cs ^= (uint8_t)*p;
	}
	char line[128];
	snprintf(line, sizeof(line), "$%s*%02X\r\n", body, cs);
	for (const char *p = line; *p != '\0'; p++) {
		parse_nmea((uint8_t)*p);
	}
}

/* ddmm.mmmm (latitude) or dddmm.mmmm (longitude) */
static void _nmea_coord(char *out, size_t len, float deg, bool lon)
{
	const float a = fabsf(deg);
	const int d = (int)a;
	const float m = (a - (float)d) * 60.0f;
	snprintf(out, len, lon ? "%03d%07.4f" : "%02d%07.4f", d, (double)m);
}

static void _simulate_gnss(float t, float h, float vz)
{
	/* position : drift towards the east during the flight only */
	const float flight_total_s = _ascent_duration_s() + _descent_duration_s();
	const float flight_s = fminf(fmaxf(t - SIM_GROUND_DURATION_S, 0.0f), flight_total_s);
	const float east_m = flight_s * SIM_DRIFT_EAST_M_S;
	const float lat = SIM_LAT0_DEG;
	const float lon = SIM_LON0_DEG + east_m / (M_PER_DEG_LAT * cosf(SIM_LAT0_DEG * SIM_PI / 180.0f));

	const uint32_t utc = SIM_UTC_START_S + (uint32_t)t;
	const unsigned hh = (utc / 3600U) % 24U;
	const unsigned mm = (utc / 60U) % 60U;
	const unsigned ss = utc % 60U;

	char lat_s[16];
	char lon_s[16];
	_nmea_coord(lat_s, sizeof(lat_s), lat, false);
	_nmea_coord(lon_s, sizeof(lon_s), lon, true);
	const char ns = (lat >= 0.0f) ? 'N' : 'S';
	const char ew = (lon >= 0.0f) ? 'E' : 'W';

	const float speed_kmh = _flying(t) ? SIM_DRIFT_EAST_M_S * 3.6f : 0.0f;
	const float speed_kn = speed_kmh / 1.852f;
	(void)vz;

	char body[110];
	snprintf(body, sizeof(body), "GPGGA,%02u%02u%02u.00,%s,%c,%s,%c,1,09,0.9,%.1f,M,20.0,M,,",
			hh, mm, ss, lat_s, ns, lon_s, ew, (double)h);
	_feed_nmea(body);
	snprintf(body, sizeof(body), "GPRMC,%02u%02u%02u.00,A,%s,%c,%s,%c,%.1f,90.0,%s,,,A",
			hh, mm, ss, lat_s, ns, lon_s, ew, (double)speed_kn, SIM_DATE_DDMMYY);
	_feed_nmea(body);
	snprintf(body, sizeof(body), "GPVTG,90.0,T,,M,%.1f,N,%.1f,K,A",
			(double)speed_kn, (double)speed_kmh);
	_feed_nmea(body);
	_feed_nmea("GPGSA,A,3,04,05,09,12,16,20,24,25,29,,,,1.8,0.9,1.5");

	/* RTC set from the simulated GNSS time (localtime of the frames) */
	(void)gps_set_rtc_time();
}

/* ------------------------------------------------------------ one step */

static void _simulate_step(uint32_t sim_ms)
{
	const float t = (float)sim_ms / 1000.0f;
	float vz;
	const float h = _altitude(t, &vz);
	const float pressure_hpa = SIM_GROUND_PRESSURE_HPA *
			expf(-(h - SIM_GROUND_ALT_M) / SIM_SCALE_HEIGHT_M);
	const float temperature_c = _air_temperature(h);
	const float humidity_pct = 60.0f * expf(-(h - SIM_GROUND_ALT_M) / 3000.0f) + 0.5f;
	const float board_temperature_c = fmaxf(25.0f - 0.8f * (h - SIM_GROUND_ALT_M) / 1000.0f, -10.0f);

	/* swinging balloon : small horizontal accelerations, slow spin */
	const bool flying = _flying(t);
	const int32_t accel_cms2[3] = {
		(int32_t)(3.0f + (flying ? 25.0f : 0.0f) * sinf(t / 7.0f)),
		(int32_t)(-2.0f + (flying ? 25.0f : 0.0f) * cosf(t / 11.0f)),
		981,
	};
	const int32_t gyro_ddps[3] = {
		(int32_t)((flying ? 30.0f : 0.0f) * sinf(t / 13.0f)),
		(int32_t)((flying ? 30.0f : 0.0f) * cosf(t / 17.0f)),
		(int32_t)(flying ? 150.0f : 0.0f),	/* 15 deg/s spin */
	};

	_simulate_gnss(t, h, vz);

	const uint32_t real_min = sim_ms / (1000U * SIM_SPEEDUP) / 60U;
	const bool imu_fault = SIM_SENSOR_FAULTS && (real_min % 5U) >= 3U;

	data_hub_update_bme(temperature_c, pressure_hpa, humidity_pct);
	if (imu_fault) {
		data_hub_report_error(DATA_HUB_IMU);
	}
	else {
		data_hub_update_imu(accel_cms2, gyro_ddps);
	}
	if (SIM_SENSOR_FAULTS) {
		data_hub_report_error(DATA_HUB_MCP);
	}
	else {
		data_hub_update_mcp((int32_t)(board_temperature_c * 100.0f));
	}
	data_hub_update_peps_test();

	flight_sensor_data_t sample = {
		.bme_valid = true,
		.imu_valid = !imu_fault,
		.gps_fix_valid = true,
		.gps_altitude_valid = true,
		.pressure_hpa = pressure_hpa,
		.temperature_c = temperature_c,
		.gps_altitude_m = h,
		.accel_x_m_s2 = (float)accel_cms2[0] / 100.0f,
		.accel_y_m_s2 = (float)accel_cms2[1] / 100.0f,
		.accel_z_m_s2 = (float)accel_cms2[2] / 100.0f,
	};
	const flight_event_t event = flight_plan_update(&sample, sim_ms);

#if SIM_TX_ON_PASSIVATION == 1
	if (event == FLIGHT_EVENT_PASSIVATION_REQUIRED) {
		/* the ground learns it at once : TELEMETRY v2 without waiting */
		_event_frame = true;
		lgw_request_period_cb();
	}
#endif

	flight_plan_snapshot_t snapshot;
	flight_plan_get_snapshot(&snapshot);
	if (event != FLIGHT_EVENT_NONE || (sim_ms / 1000U) % 600U < SIM_STEP_SIM_S) {
		printf("SIM t=%5lus alt=%7.0fm vz=%+5.1fm/s p=%7.2fhPa T=%+6.1fC phase=%s%s%s\n",
				(unsigned long)(sim_ms / 1000U), (double)h, (double)vz,
				(double)pressure_hpa, (double)temperature_c,
				flight_plan_phase_name(snapshot.phase),
				event != FLIGHT_EVENT_NONE ? " event=" : "",
				event != FLIGHT_EVENT_NONE ? flight_plan_event_name(event) : "");
	}
}

/* ------------------------------------------------------------ radio */

static void _print_frame(const char *tag, uint32_t devaddr, uint32_t fcnt,
		uint8_t fport, uint8_t sf, uint8_t fsize, uint8_t phy_size,
		uint32_t freq_hz)
{
	printf("%s devaddr=%08lx fcnt=%lu fport=%u sf=%u frm=", tag,
			(unsigned long)devaddr, (unsigned long)fcnt, fport, sf);
	for (unsigned i = 0; i < fsize; i++) {
		printf("%02x", _fpayload[i]);
	}
	printf(" phy=");
	for (unsigned i = 0; i < phy_size; i++) {
		printf("%02x", _phypayload[i]);
	}
	printf(" freq=%lu\n", (unsigned long)freq_hz);
}

static uint8_t _build_stat_v2(void)
{
	StatV2Payload_t stat;
	memset(&stat, 0, sizeof(stat));
	common_set_common_tx(&stat.tx, MISSION_RF_POWER);
	stat.tx.status.fix = gps_get_fix() ? 1 : 0;
	common_set_common_time(&stat.time);
	common_set_common_packed_location(&stat.location);
	common_set_common_sensors(&stat.sensors);
	stat.lgw = stat_lgw;
	memcpy(_fpayload, &stat, sizeof(stat));
	return sizeof(stat);
}

/* Called by the gateway listening thread every PERIODIC_CALLBACK_IN_SEC */
static void _period_cb(struct lgw_pkt_tx_s *pkt)
{
	pkt->size = 0;

	if (lgw_sx130x_endpoint == NULL) {
		puts("ERROR: no endpoint for this SX130x EUI : can not transmit");
		return;
	}

	if (SIM_TX_DURATION_S != 0 &&
	    ztimer_now(ZTIMER_SEC) - _start_s > SIM_TX_DURATION_S) {
		static bool said = false;
		if (!said) {
			puts("INFO: end of the demo : no more frames (RESET to start again)");
			said = true;
		}
		return;
	}

	/* a frame requested by a flight event is a TELEMETRY v2 : it carries the
	 * flight-plan status (phase, passivation) */
	const bool event_frame = _event_frame;
	_event_frame = false;
	if (event_frame) {
		puts("INFO: TELEMETRY v2 sent at once after the passivation");
	}
	const bool stat = !event_frame && (_counter % 3U) == 2U;
	const uint8_t fport = stat ? FPORT_STAT_V2_PAYLOAD : FPORT_TELEMETRY_V2_PAYLOAD;
	const uint8_t sf = stat ? MISSION_STAT_SF : MISSION_TELEMETRY_SF;
	uint8_t fsize;

	if (stat) {
		fsize = _build_stat_v2();
	}
	else if (!telemetry_v2_get_fpayload(_fpayload, &fsize, MISSION_RF_POWER,
			lorawan_eu868_max_fpayload(sf))) {
		puts("ERROR: can not build TELEMETRY v2");
		return;
	}

	uint8_t phy_size;
	const uint32_t devaddr = lgw_sx130x_endpoint->devaddr;
	lorawan_prepare_up_dataframe(false, devaddr, 0x00, _fcnt, fport,
			_fpayload, fsize, lgw_sx130x_endpoint->nwkskey,
			lgw_sx130x_endpoint->appskey, _phypayload, &phy_size);

	const uint32_t freq_hz = (SIM_TX_FREQ_HZ != 0) ? SIM_TX_FREQ_HZ
			: lgw_get_freq_hz(_counter % lgw_frequency_plan_size());

	_print_frame(stat ? "STATV2" : "TLMV2", devaddr, _fcnt, fport, sf, fsize,
			phy_size, freq_hz);

	pkt->tx_mode = IMMEDIATE;
	pkt->rf_chain = 0;
	pkt->rf_power = MISSION_RF_POWER;
	pkt->modulation = MOD_LORA;
	pkt->freq_hz = freq_hz;
	pkt->bandwidth = BW_125KHZ;
	pkt->datarate = sf;
	pkt->coderate = CR_LORA_4_5;
	pkt->preamble = MISSION_PREAMBLE_LEN;
	pkt->no_header = false;
	pkt->no_crc = false;
	pkt->invert_pol = false;
	memcpy(pkt->payload, _phypayload, phy_size);
	pkt->size = phy_size;

	_fcnt++;
	_counter++;
	stat_lgw.tx++;
}

/* ------------------------------------------------------------ main */

int main(void)
{
	puts("\n=== TEST TELEMETRY v2 / STAT v2 : simulated data of every source ===");
	printf("SIM_SPEEDUP=%u (step %u ms) burst=%u m TELEMETRY_SF=%u STAT_SF=%u period=%us\n",
			(unsigned)SIM_SPEEDUP, (unsigned)SIM_STEP_REAL_MS, (unsigned)SIM_BURST_ALT_M,
			(unsigned)MISSION_TELEMETRY_SF, (unsigned)MISSION_STAT_SF,
			(unsigned)PERIODIC_CALLBACK_IN_SEC);

	flight_plan_init(0);

	puts("INFO: Starting the gateway ...");
	lgw_cmd(2, (char *[]) { "lgw", "start" });
	lgw_cmd(2, (char *[]) { "lgw", "eui" });

	if (!set_endpoint()) {
		puts("ERROR: no endpoint : add the SX130x EUI to the endpoints include file");
	}

	_start_s = ztimer_now(ZTIMER_SEC);
	pkt_period_cb = _period_cb;
	lgw_cmd(2, (char *[]) { "lgw", "listen" });

	puts("INFO: simulation started");
	uint32_t step = 0;
	uint32_t next_ms = ztimer_now(ZTIMER_MSEC);
	while (1) {
		_simulate_step(step * SIM_STEP_SIM_S * 1000U);
		step++;
		/* steps on a fixed schedule : the processing time does not slow the
		 * simulated flight (passivation on time in the demo) */
		next_ms += SIM_STEP_REAL_MS;
		const uint32_t now_ms = ztimer_now(ZTIMER_MSEC);
		if ((int32_t)(next_ms - now_ms) > 0) {
			ztimer_sleep(ZTIMER_MSEC, next_ms - now_ms);
		}
	}

	return 0;
}
