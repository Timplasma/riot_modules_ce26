#include "test_common.h"

int main(void)
{
	flight_sensor_data_t sample = test_sample(1013.25f);
	flight_plan_snapshot_t snapshot;
	const uint32_t start_ms = 1000U;

	flight_plan_init(start_ms);
	sample.bme_valid = false;
	CHECK(flight_plan_update(&sample, start_ms + 9999U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_GROUND_INIT);

	sample.bme_valid = true;
	CHECK(flight_plan_update(&sample, start_ms + 10000U) ==
	      FLIGHT_EVENT_SENSOR_CHECK_STARTED);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_THINGSAT_CONFIG);

	CHECK(flight_plan_update(&sample, start_ms + 20000U) == FLIGHT_EVENT_NONE);
	CHECK(flight_plan_update(&sample, start_ms + 30000U) == FLIGHT_EVENT_NONE);
	CHECK(flight_plan_update(&sample, start_ms + 40000U) == FLIGHT_EVENT_NONE);
	CHECK(flight_plan_update(&sample, start_ms + 50000U) ==
	      FLIGHT_EVENT_SENSORS_READY);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_PEPS_CONFIG);

	CHECK(flight_plan_update(&sample, start_ms + 60000U) ==
	      FLIGHT_EVENT_PEPS_SKIPPED);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_PRELAUNCH_NOMINAL);
	CHECK(snapshot.peps_config_skipped);

	(void)flight_plan_update(&sample, start_ms + 70000U);
	sample.pressure_hpa = test_pressure_at_altitude(60.0f);
	sample.gps_altitude_m = 140.0f;
	CHECK(flight_plan_update(&sample, start_ms + 80000U) ==
	      FLIGHT_EVENT_TAKEOFF);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_ASCENT);
	CHECK(snapshot.elapsed_s == 0U);

	sample.pressure_hpa = test_pressure_at_altitude(20050.0f);
	sample.gps_altitude_m = 20130.0f;
	CHECK(flight_plan_update(&sample, start_ms + 80000U + 3599999U) ==
	      FLIGHT_EVENT_NONE);
	CHECK(flight_plan_update(&sample, start_ms + 80000U + 3600000U) ==
	      FLIGHT_EVENT_PASSIVATION_REQUIRED);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_DESCENT);
	CHECK(snapshot.passivation_required);
	CHECK(!snapshot.passivation_executed);
	CHECK(snapshot.elapsed_s == 3600U);

	sample.pressure_hpa = 950.0f;
	sample.accel_z_m_s2 = 0.0f;
	CHECK(flight_plan_update(&sample, start_ms + 80000U + 3601000U) ==
	      FLIGHT_EVENT_NONE);
	sample.accel_z_m_s2 = 9.81f;
	CHECK(flight_plan_update(&sample, start_ms + 80000U + 3602000U) ==
	      FLIGHT_EVENT_LANDED);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_LANDING);
	CHECK(flight_plan_sample_period_seconds() == 60U);

	puts("PASS: nominal mission path through landing");
	return 0;
}
