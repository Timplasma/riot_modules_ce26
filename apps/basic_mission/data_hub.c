/*
 Basic Mission
 Copyright (c) 2021-2026 UGA CSUG LIG

 Unless required by applicable law or agreed to in writing, this
 software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 CONDITIONS OF ANY KIND, either express or implied.
 */

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "mutex.h"
#include "ztimer.h"

#include "data_hub.h"
#include "lorawan_telemetry_payload.h"

/* "Not available" values of the sensor block */
#define NA_I16	INT16_MIN
#define NA_U16	UINT16_MAX
#define NA_I32	INT32_MIN
#define NA_U32	UINT32_MAX
#define NA_U8	UINT8_MAX

/* Standard gravity in cm/s2 : 1 mg = 0.980665 cm/s2 */
#define CMS2_PER_G	(980.665f)

typedef struct {
	bool received;		/* at least one good measurement */
	bool valid;			/* last measurement good (else : sentinels are sent) */
	uint32_t time_s;	/* time of the last good measurement */
} source_t;

static void _source_ok(source_t *s)
{
	s->received = true;
	s->valid = true;
	s->time_s = ztimer_now(ZTIMER_SEC);
}

static mutex_t _lock = MUTEX_INIT;

static struct {
	source_t src;
	int16_t temperature_centi_c;
	uint32_t pressure_pa;
	uint16_t humidity_centi_pct;
} _bme;

static struct {
	source_t src;
	int16_t accel_mg[3];
	int16_t gyro_ddps[3];
} _imu;

static struct {
	source_t src;
	int16_t temperature_centi_c;
} _mcp;

static struct {
	source_t src;
	uint16_t battery_bus_mv;
	int32_t battery_shunt_uv;
	int32_t battery_current_ma;
	int32_t battery_power_mw;
	int32_t solar_bus_mv;
	int32_t solar_current_ma;
	int32_t solar_power_mw;
	int16_t temperature_centi_c;
	uint8_t states;
	uint8_t error_mask;
} _peps;

/* ------------------------------------------------------------ conversions */

static int16_t _clamp_i16(int32_t v)
{
	if (v > INT16_MAX) {
		return INT16_MAX;
	}
	if (v <= INT16_MIN) {
		return INT16_MIN + 1; /* INT16_MIN is reserved for "not available" */
	}
	return (int16_t)v;
}

static uint16_t _clamp_u16(int32_t v)
{
	if (v < 0) {
		return 0;
	}
	if (v >= UINT16_MAX) {
		return UINT16_MAX - 1; /* UINT16_MAX is reserved for "not available" */
	}
	return (uint16_t)v;
}

static int32_t _round_f(float v)
{
	return (int32_t)((v >= 0.0f) ? (v + 0.5f) : (v - 0.5f));
}

static int16_t _f_to_i16(float v, float scale)
{
	if (!isfinite(v)) {
		return NA_I16;
	}
	const float s = v * scale;
	if (s >= (float)INT16_MAX) {
		return INT16_MAX;
	}
	if (s <= (float)(INT16_MIN + 1)) {
		return INT16_MIN + 1;
	}
	return (int16_t)_round_f(s);
}

static uint16_t _f_to_u16(float v, float scale)
{
	if (!isfinite(v) || v < 0.0f) {
		return NA_U16;
	}
	const float s = v * scale;
	return (s >= (float)(UINT16_MAX - 1)) ? (UINT16_MAX - 1) : (uint16_t)(s + 0.5f);
}

static uint32_t _hpa_to_pa(float pressure_hpa)
{
	if (!isfinite(pressure_hpa) || pressure_hpa <= 0.0f) {
		return NA_U32;
	}
	return (uint32_t)(pressure_hpa * 100.0f + 0.5f);
}

/* Age of the last good measurement in seconds, saturated to 254
 * (255 = never received) */
static uint8_t _age_u8(const source_t *s, uint32_t now_s)
{
	if (!s->received) {
		return NA_U8;
	}
	const uint32_t age = now_s - s->time_s;
	return (age >= (NA_U8 - 1)) ? (NA_U8 - 1) : (uint8_t)age;
}

/* ------------------------------------------------------------ updates */

void data_hub_update_bme(float temperature_c, float pressure_hpa, float humidity_pct)
{
	mutex_lock(&_lock);
	_bme.temperature_centi_c = _f_to_i16(temperature_c, 100.0f);
	_bme.pressure_pa = _hpa_to_pa(pressure_hpa);
	_bme.humidity_centi_pct = _f_to_u16(humidity_pct, 100.0f);
	_source_ok(&_bme.src);
	mutex_unlock(&_lock);
}

void data_hub_update_imu(const int32_t accel_cms2[3], const int32_t gyro_ddps[3])
{
	mutex_lock(&_lock);
	for (unsigned i = 0; i < 3; i++) {
		_imu.accel_mg[i] = _f_to_i16((float)accel_cms2[i], 1000.0f / CMS2_PER_G);
		_imu.gyro_ddps[i] = _clamp_i16(gyro_ddps[i]);
	}
	_source_ok(&_imu.src);
	mutex_unlock(&_lock);
}

void data_hub_update_mcp(int32_t temperature_centi_c)
{
	mutex_lock(&_lock);
	_mcp.temperature_centi_c = _clamp_i16(temperature_centi_c);
	_source_ok(&_mcp.src);
	mutex_unlock(&_lock);
}

void data_hub_update_peps_full(const data_hub_peps_t *peps)
{
	if (peps == NULL) {
		return;
	}
	mutex_lock(&_lock);
	_peps.battery_bus_mv = peps->battery_bus_mv;
	_peps.battery_shunt_uv = peps->battery_shunt_uv;
	_peps.battery_current_ma = peps->battery_current_ma;
	_peps.battery_power_mw = peps->battery_power_mw;
	_peps.solar_bus_mv = peps->solar_bus_mv;
	_peps.solar_current_ma = peps->solar_current_ma;
	_peps.solar_power_mw = peps->solar_power_mw;
	_peps.temperature_centi_c = peps->temperature_centi_c;
	_peps.states = peps->states;
	_peps.error_mask = peps->error_mask;
	_source_ok(&_peps.src);
	mutex_unlock(&_lock);
}

void data_hub_report_error(data_hub_source_t source)
{
	mutex_lock(&_lock);
	switch (source) {
	case DATA_HUB_PEPS:
		_peps.src.valid = false;
		break;
	case DATA_HUB_BME:
		_bme.src.valid = false;
		break;
	case DATA_HUB_IMU:
		_imu.src.valid = false;
		break;
	case DATA_HUB_MCP:
		_mcp.src.valid = false;
		break;
	}
	mutex_unlock(&_lock);
}

void data_hub_update_peps(const peps_telemetry_t *tm)
{
	if (tm == NULL || !tm->valid) {
		return;
	}
	const data_hub_peps_t peps = {
		.battery_bus_mv = _clamp_u16(tm->battery_bus_mv),
		.battery_current_ma = tm->battery_current_ma,
		.solar_bus_mv = tm->solar_bus_mv,
		.solar_current_ma = tm->solar_current_ma,
		.temperature_centi_c = _clamp_i16(tm->temperature_centi_c),
		.error_mask = tm->error_mask,
		/* Not provided by peps_telemetry_t yet (agreed format to be applied) */
		.battery_shunt_uv = NA_I32,
		.battery_power_mw = NA_I32,
		.solar_power_mw = NA_I32,
		.states = NA_U8,
	};
	data_hub_update_peps_full(&peps);
}

void data_hub_update_peps_test(void)
{
	static uint32_t n = 0;

	const uint16_t bus_mv = (uint16_t)(3700 + (n % 50));	/* 3700 .. 3749 mV */
	const int32_t current_ma = 70 + (int32_t)(n % 10);		/* 70 .. 79 mA */
	const data_hub_peps_t peps = {
		.battery_bus_mv = bus_mv,
		.battery_shunt_uv = 7610,
		.battery_current_ma = current_ma,
		.battery_power_mw = (int32_t)bus_mv * current_ma / 1000,
		.solar_bus_mv = 3100,
		.solar_current_ma = 120,
		.solar_power_mw = 372,
		.temperature_centi_c = 2306,						/* 23.06 degC */
		.states = (1U << 4) | (0U << 2) | 2U,				/* payload=1, solar=0, discharge=2 */
		.error_mask = (n % 10 == 9) ? 0x04 : 0x00,			/* TMP102 error 1 time out of 10 */
	};
	n++;
	data_hub_update_peps_full(&peps);
}

/* ------------------------------------------------------------ block */

static uint8_t *_put_u8(uint8_t *p, uint8_t v)
{
	*p++ = v;
	return p;
}

static uint8_t *_put_u16(uint8_t *p, uint16_t v)
{
	*p++ = (uint8_t)(v & 0xFF);
	*p++ = (uint8_t)(v >> 8);
	return p;
}

static uint8_t *_put_u32(uint8_t *p, uint32_t v)
{
	*p++ = (uint8_t)(v & 0xFF);
	*p++ = (uint8_t)((v >> 8) & 0xFF);
	*p++ = (uint8_t)((v >> 16) & 0xFF);
	*p++ = (uint8_t)(v >> 24);
	return p;
}

static uint8_t *_put_i16(uint8_t *p, int16_t v)
{
	return _put_u16(p, (uint16_t)v);
}

static uint8_t *_put_i32(uint8_t *p, int32_t v)
{
	return _put_u32(p, (uint32_t)v);
}

uint8_t data_hub_build_block(uint8_t *buf, uint8_t max_len, uint16_t *newest_age_s)
{
	if (newest_age_s != NULL) {
		*newest_age_s = DATA_HUB_NO_DATA_AGE;
	}
	if (max_len < TELEMETRY_V2_SENSOR_BLOCK_SIZE) {
		return 0;
	}

	uint8_t *p = buf;

	mutex_lock(&_lock);
	const uint32_t now_s = ztimer_now(ZTIMER_SEC);
	const source_t *sources[] = { &_peps.src, &_bme.src, &_imu.src, &_mcp.src };

	uint8_t valid_mask = 0;
	uint32_t newest = UINT32_MAX;
	for (unsigned i = 0; i < 4; i++) {
		if (sources[i]->valid) {
			valid_mask |= (uint8_t)(1U << i);
			const uint32_t age = now_s - sources[i]->time_s;
			if (age < newest) {
				newest = age;
			}
		}
	}

	p = _put_u8(p, TELEMETRY_V2_SENSOR_BLOCK_VERSION);
	p = _put_u8(p, valid_mask);
	for (unsigned i = 0; i < 4; i++) {
		p = _put_u8(p, _age_u8(sources[i], now_s));
	}

	/* PEPS (30 bytes, agreed format) */
	const bool pv = _peps.src.valid;
	p = _put_u16(p, pv ? _peps.battery_bus_mv : NA_U16);
	p = _put_i32(p, pv ? _peps.battery_shunt_uv : NA_I32);
	p = _put_i32(p, pv ? _peps.battery_current_ma : NA_I32);
	p = _put_i32(p, pv ? _peps.battery_power_mw : NA_I32);
	p = _put_i32(p, pv ? _peps.solar_bus_mv : NA_I32);
	p = _put_i32(p, pv ? _peps.solar_current_ma : NA_I32);
	p = _put_i32(p, pv ? _peps.solar_power_mw : NA_I32);
	p = _put_i16(p, pv ? _peps.temperature_centi_c : NA_I16);
	p = _put_u8(p, pv ? _peps.states : NA_U8);
	p = _put_u8(p, pv ? _peps.error_mask : NA_U8);

	/* BME680 (8 bytes) */
	const bool bv = _bme.src.valid;
	p = _put_i16(p, bv ? _bme.temperature_centi_c : NA_I16);
	p = _put_u32(p, bv ? _bme.pressure_pa : NA_U32);
	p = _put_u16(p, bv ? _bme.humidity_centi_pct : NA_U16);

	/* MPU6050 (12 bytes) */
	const bool iv = _imu.src.valid;
	for (unsigned i = 0; i < 3; i++) {
		p = _put_i16(p, iv ? _imu.accel_mg[i] : NA_I16);
	}
	for (unsigned i = 0; i < 3; i++) {
		p = _put_i16(p, iv ? _imu.gyro_ddps[i] : NA_I16);
	}

	/* MCP9808 (2 bytes) */
	p = _put_i16(p, _mcp.src.valid ? _mcp.temperature_centi_c : NA_I16);
	mutex_unlock(&_lock);

	if (newest_age_s != NULL && newest != UINT32_MAX) {
		*newest_age_s = (newest >= DATA_HUB_NO_DATA_AGE) ?
				(DATA_HUB_NO_DATA_AGE - 1) : (uint16_t)newest;
	}

	return (uint8_t)(p - buf);
}

void data_hub_print(void)
{
	uint8_t block[TELEMETRY_V2_SENSOR_BLOCK_SIZE];
	uint16_t age;
	const uint8_t len = data_hub_build_block(block, sizeof(block), &age);

	printf("INFO: sensor block v%u len=%u newest_age=%u s data=",
	       TELEMETRY_V2_SENSOR_BLOCK_VERSION, len, age);
	for (unsigned i = 0; i < len; i++) {
		printf("%02x", block[i]);
	}
	puts("");
}
