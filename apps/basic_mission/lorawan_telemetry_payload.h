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

/*
 * TELEMETRY v2 : the useful GNSS telemetry of v1 (without the ranging
 * microsecond counters) and the flight-plan status of v1, followed by the
 * sensor block v1 built by the data hub (ThingSAT sensors + PEPS).
 * Sent with MISSION_TELEMETRY_SF (SF9: up to 115 bytes).
 *
 * FRMPayload = TelemetryV2Header (47 bytes) + sensors_len bytes of sensor block
 */
#define FPORT_TELEMETRY_V2_PAYLOAD	(7U)

/* Format version of TELEMETRY v2 (first byte of the payload) */
#define TELEMETRY_V2_FORMAT_VERSION	(1U)

/* sensors_age value when no sensor block has been received yet */
#define TELEMETRY_V2_NO_SENSORS_AGE	(0xFFFFU)

struct __attribute__((__packed__)) TelemetryV2Header {
	/**
	 * @brief Format version (TELEMETRY_V2_FORMAT_VERSION)
	 */
	uint8_t version;

	/**
	 * @brief Status for GNSS (fix) and Tx
	 */
	common_status_s_t status;

	/**
	 * @brief Tx Power in dBm
	 */
	uint8_t txpower;

	/**
	 * @brief RTC time (seconds since Unix epoch, set from GNSS)
	 */
	uint32_t localtime;

	/**
	 * @brief GNSS position
	 */
	common_location_t location;

	/**
	 * @brief GNSS fix information, speed and track
	 */
	common_location_extra_t location_extra;

	/**
	 * Flight-plan status : same fields and encoding as TELEMETRY v1
	 * (see GNSSTelemetryPayload and flight_plan.h), except the two altitudes
	 * which are int32 : an int16 saturates at 32767 m and the flight goes
	 * above 35 km. INT32_MIN = not available.
	 */
	uint8_t flight_phase;
	uint8_t flight_event;
	uint8_t flight_status;
	uint32_t flight_elapsed_s;
	int32_t barometric_altitude_m;
	uint16_t pressure_hpa_x10;
	int16_t temperature_centi_c;
	int32_t estimated_altitude_m;

	/**
	 * @brief Seconds since the most recent source of the sensor block
	 * was received (TELEMETRY_V2_NO_SENSORS_AGE if none)
	 */
	uint16_t sensors_age;

	/**
	 * @brief Size in bytes of the sensor block following this header
	 */
	uint8_t sensors_len;
};

typedef struct TelemetryV2Header TelemetryV2Header_t;

_Static_assert(sizeof(TelemetryV2Header_t) == 47,
		"TELEMETRY v2 header must be 47 bytes (see decoder.js)");

/*
 * Sensor block v1 (built byte by byte, little endian, by data_hub.c)
 *
 * Offset Size Field
 *   0     1   block version (TELEMETRY_V2_SENSOR_BLOCK_VERSION)
 *   1     1   valid mask (TELEMETRY_V2_VALID_*) : bit set = last measurement good
 *   2     4   age of the last good measurement of PEPS, BME, IMU, MCP in
 *             seconds (uint8, saturated to 254, 255 = never received)
 *   6    30   PEPS (agreed format, Budget_Donnees.xlsx) :
 *               battery bus mV u16, battery shunt uV i32, battery current mA i32,
 *               battery power mW i32, solar bus mV i32, solar current mA i32,
 *               solar power mW i32, temperature 0.01 degC i16, states u8,
 *               error mask u8
 *  36     2   BME680 temperature 0.01 degC i16
 *  38     4   BME680 pressure Pa u32
 *  42     2   BME680 humidity 0.01 %RH u16
 *  44     6   MPU6050 acceleration X, Y, Z mg 3 x i16
 *  50     6   MPU6050 angular rate X, Y, Z 0.1 deg/s 3 x i16
 *  56     2   MCP9808 temperature 0.01 degC i16
 *
 * "Not available" values : i16 0x8000, u16 0xFFFF, i32 0x80000000,
 * u32 0xFFFFFFFF, u8 0xFF. data_hub.c clamps the ThingSAT measurements to the
 * next value, so that a real measurement is never read as "not available".
 *
 * State of a source, from its valid bit and its age :
 *   bit 1               : good, fields = last measurement (age seconds old)
 *   bit 0, age < 255    : failing (absent, I2C error, no answer) since its last
 *                         good measurement, age seconds ago; fields = "not available"
 *   bit 0, age = 255    : never received; fields = "not available"
 * A failing sensor does not stop the other sources nor the frame.
 */
#define TELEMETRY_V2_SENSOR_BLOCK_VERSION	(1U)
#define TELEMETRY_V2_SENSOR_BLOCK_SIZE		(58U)

#define TELEMETRY_V2_VALID_PEPS		(1U << 0)
#define TELEMETRY_V2_VALID_BME		(1U << 1)
#define TELEMETRY_V2_VALID_IMU		(1U << 2)
#define TELEMETRY_V2_VALID_MCP		(1U << 3)

/* TELEMETRY v2 (header + sensor block) must fit into a SF9 EU868 frame */
_Static_assert(sizeof(TelemetryV2Header_t) + TELEMETRY_V2_SENSOR_BLOCK_SIZE <= 115U,
		"TELEMETRY v2 does not fit into a SF9 EU868 frame");

#endif // _LORAWAN_TELEMETRY_PAYLOAD_H
