/*
 Basic Mission
 Copyright (c) 2021-2025 UGA CSUG LIG

 Unless required by applicable law or agreed to in writing, this
 software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 CONDITIONS OF ANY KIND, either express or implied.
 */

/*
 * Author : Didier Donsez, Université Grenoble Alpes
 */

/*
 * Thingsat Mission Scenarii :: Data structures
 */

/*
 * Types for the format of the payload into the LoRaWAN frames sent by the Thingsat payload
 */


#ifndef _LORAWAN_TELEMETRY_PAYLOAD_H
#define _LORAWAN_TELEMETRY_PAYLOAD_H

#include <stdint.h>
#include <stdbool.h>

/*
 * FPort definition for typing the payload format
 */

#include "lorawan_common_payload.h"

#define FPORT_GNSS_TELEMETRY_PAYLOAD	(5U)

/**
 * Struct for Telemetry message
 */
struct __attribute__((__packed__)) GNSSTelemetryPayload {


	common_tx_t tx;

	/**
	 * @brief Location
	 */
	common_location_t location;

	/**
	 * @brief Location
	 */
	common_location_extra_t location_extra;

	/**
	 * Flight-plan status (appended to preserve the existing field layout).
	 * barometric_altitude_m is relative to the averaged startup pressure.
	 * estimated_altitude_m is GPS-anchored and barometrically corrected.
	 */
	uint8_t flight_phase;
	uint8_t flight_event;
	uint8_t flight_status;
	uint32_t flight_elapsed_s;
	int16_t barometric_altitude_m;
	uint16_t pressure_hpa_x10;
	int16_t temperature_centi_c;
	int16_t estimated_altitude_m;

};

typedef struct GNSSTelemetryPayload GNSSTelemetryPayload_t;

#endif // _LORAWAN_TELEMETRY_PAYLOAD_H
