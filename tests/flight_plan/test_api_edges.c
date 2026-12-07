#include <math.h>

#include "test_common.h"

int main(void)
{
	flight_plan_snapshot_t snapshot;
	flight_sensor_data_t sample = test_sample(NAN);

	flight_plan_init(0U);
	CHECK(flight_plan_update(NULL, 10000U) == FLIGHT_EVENT_NONE);
	flight_plan_get_snapshot(NULL);
	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_GROUND_INIT);
	CHECK(snapshot.last_event == FLIGHT_EVENT_NONE);

	CHECK(flight_plan_update(&sample, 10000U) ==
	      FLIGHT_EVENT_SENSOR_CHECK_STARTED);
	test_snapshot(&snapshot);
	CHECK(!snapshot.measurements_valid);
	CHECK(snapshot.last_event == FLIGHT_EVENT_SENSOR_CHECK_STARTED);

	sample.pressure_hpa = 1013.25f;
	CHECK(flight_plan_update(&sample, 11000U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(snapshot.measurements_valid);
	CHECK(snapshot.last_event == FLIGHT_EVENT_SENSOR_CHECK_STARTED);

	CHECK(flight_plan_phase_name((flight_phase_t)99) != NULL);
	CHECK(flight_plan_event_name((flight_event_t)99) != NULL);
	CHECK(flight_plan_phase_name((flight_phase_t)99)[0] == 'U');
	CHECK(flight_plan_event_name((flight_event_t)99)[0] == 'U');

	puts("PASS: null arguments, non-finite pressure, and unknown enum values");
	return 0;
}
