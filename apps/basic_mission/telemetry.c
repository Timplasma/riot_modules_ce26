/*
 Basic Mission
 Copyright (c) 2021-2025 UGA CSUG LIG

 Unless required by applicable law or agreed to in writing, this
 software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 CONDITIONS OF ANY KIND, either express or implied.
 */

#include <math.h>
#include <limits.h>
#include <string.h>

#define ENABLE_DEBUG		ENABLE_DEBUG_TELEMETRY
#include "debug.h"

#include "lorawan_telemetry_payload.h"
#include "common_payload.h"
#include "flight_plan.h"
#include "data_hub.h"

#ifdef MODULE_GPS_UART
#include "parse_nmea.h"
#endif

/* Test : simulated PEPS data (Makefile.mission.mk) */
#ifndef PEPS_TEST_DATA
#define PEPS_TEST_DATA	0
#endif

static int16_t _scaled_i16(float value, float scale)
{
	if (!isfinite(value)) {
		return INT16_MIN;
	}

	float scaled = value * scale;
	if (scaled >= (float)INT16_MAX) {
		return INT16_MAX;
	}
	if (scaled <= (float)(INT16_MIN + 1)) {
		return INT16_MIN + 1;
	}

	return (int16_t)((scaled >= 0.0f) ? (scaled + 0.5f) : (scaled - 0.5f));
}

static uint16_t _pressure_hpa_x10(float pressure_hpa)
{
	if (!isfinite(pressure_hpa) || pressure_hpa <= 0.0f) {
		return UINT16_MAX;
	}

	float scaled = pressure_hpa * 10.0f;
	return (scaled >= (float)UINT16_MAX)
		? (UINT16_MAX - 1)
		: (uint16_t)(scaled + 0.5f);
}

bool telemetry_get_fpayload(
		/**
		 * @brief FPayload to fill
		 */
		uint8_t *fpayload,
		/**
		 * @brief size of FPayload to fill
		 */
		uint8_t *fpayload_size,
		/**
		 * @brief Tx Power in dBm
		 * Useful for ADR
		 */
		const uint8_t txpower
) {

	GNSSTelemetryPayload_t* telemetry_payload = (GNSSTelemetryPayload_t*) fpayload;
	*fpayload_size = sizeof(GNSSTelemetryPayload_t);

	// reset buffer
	memset(telemetry_payload,0,*fpayload_size);

	common_set_common_tx(&telemetry_payload->tx, txpower);

	common_set_common_location(&telemetry_payload->location);

	common_set_common_location_extra(&telemetry_payload->location_extra);

	flight_plan_snapshot_t flight;
	flight_plan_get_snapshot(&flight);
	telemetry_payload->flight_phase = (uint8_t)flight.phase;
	telemetry_payload->flight_event = (uint8_t)flight.last_event;
	telemetry_payload->flight_status = 0;
	if (flight.measurements_valid) {
		telemetry_payload->flight_status |= FLIGHT_STATUS_SENSORS_VALID;
	}
	if (flight.gps_fix_valid) {
		telemetry_payload->flight_status |= FLIGHT_STATUS_GPS_FIX;
	}
	if (flight.passivation_required) {
		telemetry_payload->flight_status |= FLIGHT_STATUS_PASSIVATION_REQUIRED;
	}
	if (flight.passivation_executed) {
		telemetry_payload->flight_status |= FLIGHT_STATUS_PASSIVATION_EXECUTED;
	}
	if (flight.peps_config_skipped) {
		telemetry_payload->flight_status |= FLIGHT_STATUS_PEPS_SKIPPED;
	}
	if (flight.estimated_altitude_valid) {
		telemetry_payload->flight_status |=
			FLIGHT_STATUS_FUSED_ALTITUDE_VALID;
	}
	telemetry_payload->flight_elapsed_s = flight.elapsed_s;
	telemetry_payload->barometric_altitude_m = flight.measurements_valid
		? _scaled_i16(flight.barometric_altitude_m, 1.0f) : INT16_MIN;
	telemetry_payload->pressure_hpa_x10 = flight.measurements_valid
		? _pressure_hpa_x10(flight.pressure_hpa) : UINT16_MAX;
	telemetry_payload->temperature_centi_c = flight.measurements_valid
		? _scaled_i16(flight.temperature_c, 100.0f) : INT16_MIN;
	telemetry_payload->estimated_altitude_m = flight.estimated_altitude_valid
		? _scaled_i16(flight.estimated_altitude_m, 1.0f) : INT16_MIN;

	return true;
}

/*
 * Altitude in meters for TELEMETRY v2 (int32 : no saturation at 32767 m).
 * INT32_MIN is reserved for "not available".
 */
static int32_t _altitude_i32(float altitude_m)
{
	if (!isfinite(altitude_m)) {
		return INT32_MIN;
	}
	/* +/- 2e9 m : far beyond any altitude, keeps the float to int32 cast defined */
	if (altitude_m >= 2.0e9f) {
		return INT32_MAX;
	}
	if (altitude_m <= -2.0e9f) {
		return INT32_MIN + 1;
	}
	return (int32_t)((altitude_m >= 0.0f) ? (altitude_m + 0.5f) : (altitude_m - 0.5f));
}

bool telemetry_v2_get_fpayload(
		/**
		 * @brief FPayload to fill
		 */
		uint8_t *fpayload,
		/**
		 * @brief size of FPayload to fill
		 */
		uint8_t *fpayload_size,
		/**
		 * @brief Tx Power in dBm
		 */
		const uint8_t txpower,
		/**
		 * @brief Maximum FPayload size allowed by the spreading factor
		 */
		const uint8_t max_fpayload_size
) {

	if (max_fpayload_size < sizeof(TelemetryV2Header_t)) {
		return false;
	}

	TelemetryV2Header_t* header = (TelemetryV2Header_t*) fpayload;

	// reset header
	memset(header, 0, sizeof(TelemetryV2Header_t));

	header->version = TELEMETRY_V2_FORMAT_VERSION;

	common_tx_t tx;
	common_set_common_tx(&tx, txpower);
	header->status = tx.status;
	header->txpower = tx.txpower;
#ifdef MODULE_GPS_UART
	header->status.fix = gps_get_fix() ? 1 : 0;
#endif

	common_time_t now;
	common_set_common_time(&now);
	header->localtime = now.localtime;

	common_set_common_location(&header->location);

	common_set_common_location_extra(&header->location_extra);

	// flight-plan status : same encoding as TELEMETRY v1
	flight_plan_snapshot_t flight;
	flight_plan_get_snapshot(&flight);
	header->flight_phase = (uint8_t)flight.phase;
	header->flight_event = (uint8_t)flight.last_event;
	header->flight_status = 0;
	if (flight.measurements_valid) {
		header->flight_status |= FLIGHT_STATUS_SENSORS_VALID;
	}
	if (flight.gps_fix_valid) {
		header->flight_status |= FLIGHT_STATUS_GPS_FIX;
	}
	if (flight.passivation_required) {
		header->flight_status |= FLIGHT_STATUS_PASSIVATION_REQUIRED;
	}
	if (flight.passivation_executed) {
		header->flight_status |= FLIGHT_STATUS_PASSIVATION_EXECUTED;
	}
	if (flight.peps_config_skipped) {
		header->flight_status |= FLIGHT_STATUS_PEPS_SKIPPED;
	}
	if (flight.estimated_altitude_valid) {
		header->flight_status |= FLIGHT_STATUS_FUSED_ALTITUDE_VALID;
	}
	header->flight_elapsed_s = flight.elapsed_s;
	header->barometric_altitude_m = flight.measurements_valid
		? _altitude_i32(flight.barometric_altitude_m) : INT32_MIN;
	header->pressure_hpa_x10 = flight.measurements_valid
		? _pressure_hpa_x10(flight.pressure_hpa) : UINT16_MAX;
	header->temperature_centi_c = flight.measurements_valid
		? _scaled_i16(flight.temperature_c, 100.0f) : INT16_MIN;
	header->estimated_altitude_m = flight.estimated_altitude_valid
		? _altitude_i32(flight.estimated_altitude_m) : INT32_MIN;

#if PEPS_TEST_DATA == 1
	/* Test : simulated PEPS data, refreshed at each frame so that the test does
	 * not depend on the sensor polling thread (disabled if a sensor is missing) */
	data_hub_update_peps_test();
#endif

	// sensor block v1 (ThingSAT sensors + PEPS) built by the data hub, if it fits
	uint16_t sensors_age;
	const uint8_t sensors_len = data_hub_build_block(
			fpayload + sizeof(TelemetryV2Header_t),
			max_fpayload_size - sizeof(TelemetryV2Header_t),
			&sensors_age);
	header->sensors_age = sensors_age;
	header->sensors_len = sensors_len;

	*fpayload_size = sizeof(TelemetryV2Header_t) + sensors_len;

	DEBUG("INFO: telemetry v2 (header=%u sensors=%u age=%u)\n",
			(unsigned)sizeof(TelemetryV2Header_t), sensors_len, sensors_age);

	return true;
}
