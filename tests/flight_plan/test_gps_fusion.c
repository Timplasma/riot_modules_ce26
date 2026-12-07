#include <math.h>

#include "test_common.h"

int main(void)
{
	flight_plan_snapshot_t snapshot;
	flight_sensor_data_t sample =
		test_sample(test_pressure_at_altitude(0.0f));

	flight_plan_init(0U);
	sample.gps_altitude_m = 99.0f;
	CHECK(flight_plan_update(&sample, 10000U) ==
	      FLIGHT_EVENT_SENSOR_CHECK_STARTED);

	sample.pressure_hpa = test_pressure_at_altitude(10.0f);
	sample.gps_altitude_m = 101.0f;
	CHECK(flight_plan_update(&sample, 20000U) == FLIGHT_EVENT_NONE);

	sample.pressure_hpa = test_pressure_at_altitude(20.0f);
	sample.gps_altitude_m = 100.0f;
	CHECK(flight_plan_update(&sample, 30000U) == FLIGHT_EVENT_NONE);
	sample.pressure_hpa = test_pressure_at_altitude(30.0f);
	CHECK(flight_plan_update(&sample, 40000U) == FLIGHT_EVENT_NONE);

	test_snapshot(&snapshot);
	CHECK(snapshot.barometric_altitude_valid);
	CHECK(snapshot.estimated_altitude_valid);
	CHECK(snapshot.barometric_altitude_m > 10.0f);
	CHECK(snapshot.barometric_altitude_m < 20.0f);
	CHECK(fabsf(snapshot.estimated_altitude_m - 100.0f) < 1.0f);

	CHECK(flight_plan_update(&sample, 50000U) == FLIGHT_EVENT_SENSORS_READY);
	CHECK(flight_plan_update(&sample, 60000U) == FLIGHT_EVENT_PEPS_SKIPPED);
	(void)flight_plan_update(&sample, 70000U);

	for (uint32_t i = 1U; i <= 25U; ++i) {
		sample.pressure_hpa =
			test_pressure_at_altitude(30.0f + (float)i * 10.0f);
		sample.gps_altitude_m = 100.0f;
		CHECK(flight_plan_update(&sample, 70000U + i * 10000U) ==
		      FLIGHT_EVENT_NONE);
	}

	test_snapshot(&snapshot);
	CHECK(snapshot.phase == FLIGHT_PHASE_PRELAUNCH_NOMINAL);
	CHECK(snapshot.barometric_altitude_m > 240.0f);
	CHECK(snapshot.estimated_altitude_valid);
	CHECK(fabsf(snapshot.estimated_altitude_m - 100.0f) < 20.0f);

	sample.gps_fix_valid = false;
	sample.gps_altitude_valid = false;
	sample.pressure_hpa = test_pressure_at_altitude(290.0f);
	CHECK(flight_plan_update(&sample, 330000U) == FLIGHT_EVENT_NONE);
	test_snapshot(&snapshot);
	CHECK(!snapshot.gps_altitude_valid);
	CHECK(snapshot.estimated_altitude_valid);
	CHECK(snapshot.estimated_altitude_m > 100.0f);

	puts("PASS: averaged GPS baseline, barometric drift correction, and GPS-loss fallback");
	return 0;
}
