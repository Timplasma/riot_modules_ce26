#include "test_common.h"

int main(void)
{
	uint32_t launch_ms;
	flight_plan_snapshot_t snapshot;
	flight_sensor_data_t sample;

	CHECK(test_reach_ascent(0U, &launch_ms));
	sample = test_sample(test_pressure_at_altitude(19999.0f));
	sample.gps_altitude_m = 20079.0f;
	CHECK(flight_plan_update(&sample, launch_ms + 3599999U) == FLIGHT_EVENT_NONE);
	CHECK(flight_plan_update(&sample, launch_ms + 3600000U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_ASCENT);
	CHECK(!snapshot.passivation_required);

	sample.pressure_hpa = test_pressure_at_altitude(20001.0f);
	sample.gps_altitude_m = 20081.0f;
	CHECK(flight_plan_update(&sample, launch_ms + 3600001U) ==
	      FLIGHT_EVENT_PASSIVATION_REQUIRED);
	test_snapshot(&snapshot);
	CHECK(snapshot.passivation_required);
	CHECK(!snapshot.passivation_executed);

	CHECK(test_reach_ascent(0U, &launch_ms));
	sample = test_sample(1013.25f);
	sample.bme_valid = false;
	CHECK(flight_plan_update(&sample, launch_ms + 5400000U) ==
	      FLIGHT_EVENT_PASSIVATION_REQUIRED);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_DESCENT);
	CHECK(snapshot.passivation_required);

	puts("PASS: altitude/time threshold and timeout passivation behavior");
	return 0;
}
