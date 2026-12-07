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
	test_snapshot(&snapshot);

	CHECK(snapshot.phase == FLIGHT_PHASE_PASSIVATION_SEQUENCE);
	CHECK(flight_plan_update(&sample, launch_ms + 3600001U) ==
	      FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_DESCENT);

	puts("PASS: passivation-sequence phase was visited");
	return 0;
}
