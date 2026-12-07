#include "test_common.h"

int main(void)
{
	uint32_t launch_ms;
	flight_plan_snapshot_t snapshot;
	flight_sensor_data_t sample;

	CHECK(test_reach_ascent(0U, &launch_ms));
	sample = test_sample(test_pressure_at_altitude(20050.0f));
	sample.gps_altitude_m = 20130.0f;
	CHECK(flight_plan_update(&sample, launch_ms + 3600000U) ==
	      FLIGHT_EVENT_PASSIVATION_REQUIRED);

	sample.pressure_hpa = 900.0f;
	CHECK(flight_plan_update(&sample, launch_ms + 3601000U) ==
	      FLIGHT_EVENT_NONE);
	sample.pressure_hpa = 950.0f;
	sample.accel_z_m_s2 = 12.0f;
	CHECK(flight_plan_update(&sample, launch_ms + 3602000U) ==
	      FLIGHT_EVENT_NONE);
	sample.accel_z_m_s2 = 0.0f;
	CHECK(flight_plan_update(&sample, launch_ms + 3603000U) ==
	      FLIGHT_EVENT_NONE);

	sample.accel_z_m_s2 = 8.5f;
	CHECK(flight_plan_update(&sample, launch_ms + 3604000U) ==
	      FLIGHT_EVENT_LANDED);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_LANDING);
	CHECK(flight_plan_sample_period_seconds() == 60U);

	puts("PASS: landing requires pressure and acceleration thresholds");
	return 0;
}
