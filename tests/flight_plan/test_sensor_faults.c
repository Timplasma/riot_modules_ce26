#include <math.h>

#include "test_common.h"

int main(void)
{
	const uint32_t start_ms = 0U;
	flight_sensor_data_t sample = test_sample(1013.25f);
	flight_plan_snapshot_t snapshot;

	flight_plan_init(start_ms);
	(void)flight_plan_update(&sample, 10000U);

	sample.bme_valid = false;
	CHECK(flight_plan_update(&sample, 11000U) == FLIGHT_EVENT_NONE);
	sample = test_sample(1013.25f);
	CHECK(flight_plan_update(&sample, 15000U) == FLIGHT_EVENT_NONE);
	CHECK(flight_plan_update(&sample, 24999U) == FLIGHT_EVENT_NONE);
	CHECK(flight_plan_update(&sample, 25000U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_THINGSAT_CONFIG);
	CHECK(flight_plan_update(&sample, 35000U) == FLIGHT_EVENT_SENSORS_READY);

	CHECK(test_reach_prelaunch(0U));
	flight_plan_init(0U);
	sample = test_sample(1013.25f);
	(void)flight_plan_update(&sample, 10000U);
	sample.temperature_c = 50.0f;
	CHECK(flight_plan_update(&sample, 11000U) == FLIGHT_EVENT_NONE);
	sample = test_sample(1013.25f);
	sample.pressure_hpa = 1100.0f;
	CHECK(flight_plan_update(&sample, 12000U) == FLIGHT_EVENT_NONE);
	sample = test_sample(1013.25f);
	sample.accel_x_m_s2 = NAN;
	CHECK(flight_plan_update(&sample, 13000U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_THINGSAT_CONFIG);

	flight_plan_init(0U);
	sample = test_sample(1013.25f);
	(void)flight_plan_update(&sample, 10000U);
	sample.imu_valid = false;
	CHECK(flight_plan_update(&sample, 11000U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(!snapshot.measurements_valid);
	CHECK(snapshot.gps_fix_valid);

	puts("PASS: invalid sensors block readiness; stable readings recover");
	return 0;
}
