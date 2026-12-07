#include "test_common.h"

int main(void)
{
	const uint32_t start_ms = 0U;
	const float baseline_pressure = 1013.25f;
	flight_sensor_data_t sample;
	flight_plan_snapshot_t snapshot;

	CHECK(test_reach_prelaunch(start_ms));
	(void)flight_plan_update(&(flight_sensor_data_t){
		.bme_valid = true,
		.imu_valid = true,
		.pressure_hpa = baseline_pressure,
		.temperature_c = 20.0f,
		.accel_z_m_s2 = 9.81f,
	}, 30002U);

	sample = test_sample(test_pressure_at_altitude(49.0f));
	CHECK(flight_plan_update(&sample, 40002U) == FLIGHT_EVENT_NONE);

	sample.pressure_hpa = test_pressure_at_altitude(50.5f);
	CHECK(flight_plan_update(&sample, 41002U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_PRELAUNCH_NOMINAL);

	sample.pressure_hpa = test_pressure_at_altitude(54.0f);
	CHECK(flight_plan_update(&sample, 42002U) == FLIGHT_EVENT_TAKEOFF);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_ASCENT);

	puts("PASS: altitude-only and sub-threshold-speed changes do not trigger takeoff");
	return 0;
}
