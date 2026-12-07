/*
 Basic Mission
 Copyright (c) 2021-2026 UGA CSUG LIG

 Unless required by applicable law or agreed to in writing, this
 software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 CONDITIONS OF ANY KIND, either express or implied.
 */

/*
 * Data hub of the ThingSAT board (central board).
 *
 * Keeps the latest measurement of every source with its timestamp:
 *   - ThingSAT sensors (I2C) : BME680, MPU6050, MCP9808
 *   - PEPS subsystem (UART 0) : battery, solar, temperature, states
 * and builds the sensor block v1 sent into TELEMETRY v2 (see
 * lorawan_telemetry_payload.h and Budget_Donnees.md).
 *
 * The update functions take plain values (no driver types) so that the hub
 * does not depend on the sensor drivers. They are thread safe.
 */

#ifndef APPS_BASIC_MISSION_DATA_HUB_H_
#define APPS_BASIC_MISSION_DATA_HUB_H_

#include <stdbool.h>
#include <stdint.h>

#include "peps_link.h"

/* Age (in seconds) reported when a source has never been received */
#define DATA_HUB_NO_DATA_AGE		(0xFFFFU)

/**
 * @brief Store a BME680 measurement (ThingSAT)
 */
void data_hub_update_bme(float temperature_c, float pressure_hpa, float humidity_pct);

/**
 * @brief Store a MPU6050 measurement (ThingSAT)
 *
 * @param accel_cms2  acceleration X, Y, Z in cm/s2 (mpu6050_data_t)
 * @param gyro_ddps   angular rate X, Y, Z in 0.1 deg/s (mpu6050_data_t)
 */
void data_hub_update_imu(const int32_t accel_cms2[3], const int32_t gyro_ddps[3]);

/**
 * @brief Store a MCP9808 measurement (ThingSAT board temperature)
 */
void data_hub_update_mcp(int32_t temperature_centi_c);

/**
 * @brief Store a PEPS telemetry (UART 0)
 *
 * The fields of the agreed PEPS format that peps_telemetry_t does not
 * provide yet (shunt voltage, powers, states) are sent as "not available".
 */
void data_hub_update_peps(const peps_telemetry_t *tm);

/**
 * @brief Build the sensor block v1 (TELEMETRY_V2_SENSOR_BLOCK_SIZE bytes)
 *
 * @param[out] buf            destination
 * @param[in]  max_len        room left in the destination
 * @param[out] newest_age_s   age of the most recent source
 *                            (DATA_HUB_NO_DATA_AGE if none), can be NULL
 *
 * @return size of the block, 0 if it does not fit into max_len
 */
uint8_t data_hub_build_block(uint8_t *buf, uint8_t max_len, uint16_t *newest_age_s);

/**
 * @brief Print the latest values of every source (debug)
 */
void data_hub_print(void);

#endif /* APPS_BASIC_MISSION_DATA_HUB_H_ */
