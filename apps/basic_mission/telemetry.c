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
