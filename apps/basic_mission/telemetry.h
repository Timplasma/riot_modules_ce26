/*
 Basic Mission
 Copyright (c) 2021-2025 UGA CSUG LIG

 Unless required by applicable law or agreed to in writing, this
 software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 CONDITIONS OF ANY KIND, either express or implied.
 */

#ifndef APPS_BASIC_MISSION_TELEMETRY_H_
#define APPS_BASIC_MISSION_TELEMETRY_H_

#include "lorawan_telemetry_payload.h"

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
);

/**
 * @brief Build the TELEMETRY v2 FPayload (header + latest sensor block)
 *
 * @param max_fpayload_size maximum FPayload size for the spreading factor used
 *                          (see lorawan_eu868_max_fpayload())
 */
bool telemetry_v2_get_fpayload(uint8_t *fpayload, uint8_t *fpayload_size,
		const uint8_t txpower, const uint8_t max_fpayload_size);

#endif /* APPS_BASIC_MISSION_TELEMETRY_H_ */
