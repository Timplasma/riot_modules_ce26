#include "test_common.h"

int main(void)
{
	const uint32_t start_ms = UINT32_MAX - 5000U;
	flight_sensor_data_t sample = test_sample(1013.25f);
	flight_plan_snapshot_t snapshot;

	CHECK(test_reach_prelaunch(start_ms));
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_PRELAUNCH_NOMINAL);

	sample.pressure_hpa = test_pressure_at_altitude(60.0f);
	sample.gps_altitude_m = 140.0f;
	CHECK(flight_plan_update(&sample, start_ms + 80000U) ==
	      FLIGHT_EVENT_TAKEOFF);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_ASCENT);

	puts("PASS: unsigned millisecond clock wraparound");
	return 0;
}
