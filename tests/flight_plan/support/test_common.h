#ifndef FLIGHT_PLAN_TEST_COMMON_H
#define FLIGHT_PLAN_TEST_COMMON_H

#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "flight_plan.h"

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "%s:%d: check failed: %s\n", \
			        __FILE__, __LINE__, #condition); \
			return 1; \
		} \
	} while (0)

static inline flight_sensor_data_t test_sample(float pressure_hpa)
{
	return (flight_sensor_data_t) {
		.bme_valid = true,
		.imu_valid = true,
		.gps_fix_valid = true,
		.gps_altitude_valid = true,
		.pressure_hpa = pressure_hpa,
		.temperature_c = 20.0f,
		.gps_altitude_m = 80.0f,
		.accel_x_m_s2 = 0.0f,
		.accel_y_m_s2 = 0.0f,
		.accel_z_m_s2 = 9.81f,
	};
}

static inline float test_pressure_at_altitude(float altitude_m)
{
	const float sea_level_pressure_hpa = 1013.25f;
	return sea_level_pressure_hpa *
	       powf(1.0f - altitude_m / 44330.0f, 1.0f / 0.1903f);
}

static inline void test_snapshot(flight_plan_snapshot_t *snapshot)
{
	flight_plan_get_snapshot(snapshot);
}

static inline bool test_reach_prelaunch(uint32_t start_ms)
{
	flight_sensor_data_t sample = test_sample(1013.25f);
	flight_plan_init(start_ms);

	if (flight_plan_update(&sample, start_ms + 10000U) !=
	    FLIGHT_EVENT_SENSOR_CHECK_STARTED) {
		return false;
	}
	if (flight_plan_update(&sample, start_ms + 20000U) !=
	    FLIGHT_EVENT_NONE) {
		return false;
	}
	if (flight_plan_update(&sample, start_ms + 30000U) !=
	    FLIGHT_EVENT_NONE) {
		return false;
	}
	if (flight_plan_update(&sample, start_ms + 40000U) !=
	    FLIGHT_EVENT_NONE) {
		return false;
	}
	if (flight_plan_update(&sample, start_ms + 50000U) !=
	    FLIGHT_EVENT_SENSORS_READY) {
		return false;
	}
	if (flight_plan_update(&sample, start_ms + 60000U) !=
	    FLIGHT_EVENT_PEPS_SKIPPED) {
		return false;
	}

	(void)flight_plan_update(&sample, start_ms + 70000U);
	return true;
}

static inline bool test_reach_ascent(uint32_t start_ms, uint32_t *launch_ms)
{
	if (!test_reach_prelaunch(start_ms)) {
		return false;
	}

	flight_sensor_data_t sample = test_sample(test_pressure_at_altitude(60.0f));
	sample.gps_altitude_m = 140.0f;
	*launch_ms = start_ms + 80000U;
	return flight_plan_update(&sample, *launch_ms) == FLIGHT_EVENT_TAKEOFF;
}

#endif
