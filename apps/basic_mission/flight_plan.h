#ifndef BASIC_MISSION_FLIGHT_PLAN_H
#define BASIC_MISSION_FLIGHT_PLAN_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
	FLIGHT_PHASE_GROUND_INIT = 0,
	FLIGHT_PHASE_THINGSAT_CONFIG = 1,
	FLIGHT_PHASE_PEPS_CONFIG = 2,
	FLIGHT_PHASE_PRELAUNCH_NOMINAL = 3,
	FLIGHT_PHASE_ASCENT = 4,
	FLIGHT_PHASE_PASSIVATION_SEQUENCE = 5,
	FLIGHT_PHASE_DESCENT = 6,
	FLIGHT_PHASE_LANDING = 7
} flight_phase_t;

typedef enum {
	FLIGHT_EVENT_NONE = 0,
	FLIGHT_EVENT_SENSOR_CHECK_STARTED = 1,
	FLIGHT_EVENT_SENSORS_READY = 2,
	FLIGHT_EVENT_PEPS_SKIPPED = 3,
	FLIGHT_EVENT_TAKEOFF = 4,
	FLIGHT_EVENT_PASSIVATION_REQUIRED = 5,
	FLIGHT_EVENT_LANDED = 6
} flight_event_t;

#define FLIGHT_STATUS_SENSORS_VALID       (1U << 0)
#define FLIGHT_STATUS_GPS_FIX              (1U << 1)
#define FLIGHT_STATUS_PASSIVATION_REQUIRED (1U << 2)
#define FLIGHT_STATUS_PASSIVATION_EXECUTED (1U << 3)
#define FLIGHT_STATUS_PEPS_SKIPPED         (1U << 4)
#define FLIGHT_STATUS_FUSED_ALTITUDE_VALID (1U << 5)

typedef struct {
	bool bme_valid;
	bool imu_valid;
	bool gps_fix_valid;
	bool gps_altitude_valid;
	float pressure_hpa;
	float temperature_c;
	float gps_altitude_m;
	float accel_x_m_s2;
	float accel_y_m_s2;
	float accel_z_m_s2;
} flight_sensor_data_t;

typedef struct {
	flight_phase_t phase;
	flight_event_t last_event;
	bool measurements_valid;
	bool barometric_altitude_valid;
	bool gps_fix_valid;
	bool gps_altitude_valid;
	bool estimated_altitude_valid;
	bool peps_config_skipped;
	bool passivation_required;
	bool passivation_executed;
	uint32_t elapsed_s;
	float barometric_altitude_m;
	float estimated_altitude_m;
	float pressure_hpa;
	float temperature_c;
} flight_plan_snapshot_t;

void flight_plan_init(uint32_t now_ms);
flight_event_t flight_plan_update(const flight_sensor_data_t *data,
                                  uint32_t now_ms);
void flight_plan_get_snapshot(flight_plan_snapshot_t *snapshot);
uint32_t flight_plan_sample_period_seconds(void);
const char *flight_plan_phase_name(flight_phase_t phase);
const char *flight_plan_event_name(flight_event_t event);

#endif
