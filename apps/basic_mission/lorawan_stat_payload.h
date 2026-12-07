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

#ifndef _LORAWAN_STAT_PAYLOAD_H
#define _LORAWAN_STAT_PAYLOAD_H

#include <stdint.h>
#include <stdbool.h>

#include "lorawan_common_payload.h"

/*
 * FPort definition for typing the payload format
 */

#define FPORT_STAT_PAYLOAD	(6U)

/**
 * Struct for Stat for Ranging
 */
struct __attribute__((__packed__)) stat_ranging {


	/**
	 * @brief counter of sent Range1 frames
	 */
	uint16_t range1_tx;

	/**
	 * @brief counter of received Range1 frames counter from friends (LSB of uint32_t since boot time)
	 */
	uint16_t range1_rx;

	/**
	 * @brief counter of received Range2 frames counter from friends (LSB of uint32_t since boot time)
	 */
	uint16_t range2_rx;

	/**
	 * @brief counter of received Range2 frames counter from friends (LSB of uint32_t since boot time)
	 */
	uint16_t range3_rx;

	/**
	 * @brief counter of received Range2 frames counter from friends for myself (LSB of uint32_t since boot time)
	 */
	uint16_t range2_rx_replies;


};

typedef struct stat_ranging stat_ranging_t;

/**
 * Struct for Stat for LGW
 */
struct __attribute__((__packed__)) stat_lgw {
	/**
	 * @brief counter of received frames (LSB of uint32_t since boot time)
	 */
	uint16_t rx;

	/**
	 * @brief counter of received frames with bad CRC (LSB of uint32_t since boot time)
	 */
	uint16_t rx_bad_crc;

	/**
	 * @brief counter of received frames from friends (LSB of uint32_t since boot time)
	 */
	uint16_t rx_friends;

	/**
	 * @brief counter of received frames from friends with bad MIC (LSB of uint32_t since boot time)
	 */
	uint16_t rx_bad_mic;

	/**
	 * @brief counter of received frames from friends with older fcnts
	 */
	uint16_t rx_replay;

	/**
	 * @brief counter of transmitted frames counter including repeated (LSB of uint32_t since boot time)
	 */
	uint16_t tx;

	/**
	 * @brief counter of repeated frames counter including repeated (LSB of uint32_t since boot time)
	 */
	uint16_t tx_repeat;
};

typedef struct stat_lgw stat_lgw_t;

/**
 * Struct for Stat message
 */
struct __attribute__((__packed__)) StatPayload {

	common_tx_t tx;

	common_time_t time;

	stat_lgw_t lgw;

	stat_ranging_t ranging;

	common_packed_location_t location;

	common_sensors_t sensors;
};

typedef struct StatPayload StatPayload_t;

/*
 * STAT v2 : same content as STAT (v1) without the ranging statistics
 * (ranging is not used). Mainly used for the robust GNSS position and the
 * gateway statistics: it is sent with a high spreading factor (MISSION_STAT_SF).
 */
#define FPORT_STAT_V2_PAYLOAD	(8U)

struct __attribute__((__packed__)) StatV2Payload {
	/**
	 * @brief Status for GNSS (fix) and Tx
	 */
	common_tx_t tx;

	/**
	 * @brief Uptime and RTC time
	 */
	common_time_t time;

	/**
	 * @brief Gateway statistics
	 */
	stat_lgw_t lgw;

	/**
	 * @brief GNSS position (packed)
	 */
	common_packed_location_t location;

	/**
	 * @brief Internal sensors (vbat, ts)
	 */
	common_sensors_t sensors;
};

typedef struct StatV2Payload StatV2Payload_t;

/* STAT v2 is sent with SF10 to SF12: it must fit into 51 bytes */
_Static_assert(sizeof(StatV2Payload_t) <= LORAWAN_EU868_MAX_FPAYLOAD_SF10_SF12,
		"STAT v2 payload does not fit into a SF10-SF12 EU868 frame");

#endif // _LORAWAN_STAT_PAYLOAD_H
