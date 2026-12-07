#include <math.h>
#include <string.h>

#include "mutex.h"

#include "flight_plan.h"

#define GROUND_STABILIZATION_MS       (10000U)
#define SENSOR_STABILITY_MS           (10000U)
#define PRESSURE_BASELINE_SAMPLES     (4U)
#define GPS_BASELINE_MIN_SAMPLES      (3U)
#define GPS_CORRECTION_TIME_MS        (15000.0f)
#define TAKEOFF_ALTITUDE_DELTA_M      (50.0f)
#define TAKEOFF_VERTICAL_SPEED_M_S    (2.0f)
#define PASSIVATION_MIN_FLIGHT_MS     (3600000U)
#define PASSIVATION_TIMEOUT_MS        (5400000U)
#define PASSIVATION_ALTITUDE_M        (20000.0f)
#define LANDING_POLL_PERIOD_SECONDS   (60U)
#define NOMINAL_POLL_PERIOD_SECONDS   (10U)

typedef struct {
	flight_plan_snapshot_t snapshot;
	uint32_t phase_started_ms;
	uint32_t sensor_stable_since_ms;
	bool sensor_stability_started;
	bool reference_pressure_set;
	float reference_pressure_hpa;
	float pressure_baseline_sum_hpa;
	uint8_t pressure_baseline_samples;
	float gps_baseline_sum_m;
	uint8_t gps_baseline_samples;
	bool gps_altitude_offset_set;
	bool gps_baseline_alignment_pending;
	float gps_altitude_offset_m;
	uint32_t last_gps_correction_ms;
	bool gps_correction_time_set;
	bool ground_altitude_set;
	float ground_altitude_m;
	float previous_altitude_m;
	uint32_t previous_measurement_ms;
	uint32_t launch_timestamp_ms;
	bool launch_timer_started;
} flight_plan_state_t;

static mutex_t _state_mutex = MUTEX_INIT;
static flight_plan_state_t _state;

static void _set_event(flight_event_t event)
{
	if (event != FLIGHT_EVENT_NONE) {
		_state.snapshot.last_event = event;
	}
}

static void _set_phase(flight_phase_t phase, uint32_t now_ms)
{
	_state.snapshot.phase = phase;
	_state.phase_started_ms = now_ms;
}

static bool _sensor_test_passes(const flight_plan_snapshot_t *snapshot,
                                const flight_sensor_data_t *data)
{
	return snapshot->measurements_valid && snapshot->barometric_altitude_valid &&
	       data->bme_valid && data->imu_valid &&
	       isfinite(snapshot->barometric_altitude_m) &&
	       isfinite(snapshot->pressure_hpa) &&
	       isfinite(snapshot->temperature_c) &&
	       snapshot->barometric_altitude_m >= -10.0f &&
	       snapshot->barometric_altitude_m <= 2000.0f &&
	       snapshot->pressure_hpa > 300.0f &&
	       snapshot->pressure_hpa < 1100.0f &&
	       snapshot->temperature_c > -20.0f &&
	       snapshot->temperature_c < 50.0f;
}

static bool _pressure_is_valid(const flight_sensor_data_t *data)
{
	return data->bme_valid && isfinite(data->pressure_hpa) &&
	       data->pressure_hpa > 10.0f && data->pressure_hpa < 1200.0f &&
	       isfinite(data->temperature_c);
}

static bool _gps_altitude_is_valid(const flight_sensor_data_t *data)
{
	return data->gps_fix_valid && data->gps_altitude_valid &&
	       isfinite(data->gps_altitude_m) &&
	       data->gps_altitude_m > -1000.0f &&
	       data->gps_altitude_m < 100000.0f;
}

static float _flight_altitude(const flight_plan_snapshot_t *snapshot)
{
	return snapshot->estimated_altitude_valid
		? snapshot->estimated_altitude_m
		: snapshot->barometric_altitude_m;
}

static void _collect_pressure_baseline(const flight_sensor_data_t *data)
{
	if (_state.reference_pressure_set || !_pressure_is_valid(data)) {
		return;
	}

	_state.pressure_baseline_sum_hpa += data->pressure_hpa;
	++_state.pressure_baseline_samples;
	if (_gps_altitude_is_valid(data)) {
		_state.gps_baseline_sum_m += data->gps_altitude_m;
		++_state.gps_baseline_samples;
	}

	if (_state.pressure_baseline_samples >= PRESSURE_BASELINE_SAMPLES) {
		_state.reference_pressure_hpa =
			_state.pressure_baseline_sum_hpa /
			(float)_state.pressure_baseline_samples;
		_state.reference_pressure_set = true;
		if (_state.gps_baseline_samples >= GPS_BASELINE_MIN_SAMPLES) {
			_state.gps_altitude_offset_m =
				_state.gps_baseline_sum_m /
				(float)_state.gps_baseline_samples;
			_state.gps_altitude_offset_set = true;
			_state.gps_baseline_alignment_pending = true;
		}
	}
}

void flight_plan_init(uint32_t now_ms)
{
	mutex_lock(&_state_mutex);
	memset(&_state, 0, sizeof(_state));
	_state.snapshot.phase = FLIGHT_PHASE_GROUND_INIT;
	_state.phase_started_ms = now_ms;
	mutex_unlock(&_state_mutex);
}

flight_event_t flight_plan_update(const flight_sensor_data_t *data,
                                  uint32_t now_ms)
{
	if (data == NULL) {
		return FLIGHT_EVENT_NONE;
	}

	mutex_lock(&_state_mutex);

	flight_event_t event = FLIGHT_EVENT_NONE;
	flight_plan_snapshot_t *snapshot = &_state.snapshot;
	snapshot->gps_fix_valid = data->gps_fix_valid;
	snapshot->gps_altitude_valid = _gps_altitude_is_valid(data);
	snapshot->measurements_valid = false;
	snapshot->barometric_altitude_valid = false;
	snapshot->estimated_altitude_valid = false;

	if (_pressure_is_valid(data)) {
		snapshot->pressure_hpa = data->pressure_hpa;
		snapshot->temperature_c = data->temperature_c;
		_collect_pressure_baseline(data);

		if (_state.reference_pressure_set) {
			float ratio = data->pressure_hpa / _state.reference_pressure_hpa;
			float altitude = 44330.0f * (1.0f - powf(ratio, 0.1903f));
			if (isfinite(altitude)) {
				snapshot->barometric_altitude_m = altitude;
				snapshot->barometric_altitude_valid = true;

				if (_state.gps_baseline_alignment_pending) {
					_state.gps_altitude_offset_m -= altitude;
					_state.gps_baseline_alignment_pending = false;
				}

				if (snapshot->gps_altitude_valid) {
					if (!_state.gps_altitude_offset_set) {
						_state.gps_altitude_offset_m =
							data->gps_altitude_m - altitude;
						_state.gps_altitude_offset_set = true;
					}
					else {
						uint32_t elapsed_ms =
							(uint32_t)(now_ms -
							           _state.last_gps_correction_ms);
						if (!_state.gps_correction_time_set) {
							_state.gps_correction_time_set = true;
						}
						else if (elapsed_ms > 0U) {
							float alpha = (float)elapsed_ms /
							              (GPS_CORRECTION_TIME_MS +
							               (float)elapsed_ms);
							float measured_offset =
								data->gps_altitude_m - altitude;
							_state.gps_altitude_offset_m += alpha *
								(measured_offset -
								 _state.gps_altitude_offset_m);
						}
					}
					_state.last_gps_correction_ms = now_ms;
					_state.gps_correction_time_set = true;
				}

				if (_state.gps_altitude_offset_set) {
					snapshot->estimated_altitude_m =
						altitude + _state.gps_altitude_offset_m;
					snapshot->estimated_altitude_valid = true;
				}
			}
		}

		snapshot->measurements_valid = data->imu_valid &&
		                               isfinite(data->accel_x_m_s2) &&
		                               isfinite(data->accel_y_m_s2) &&
		                               isfinite(data->accel_z_m_s2);
	}

	switch (snapshot->phase) {
	case FLIGHT_PHASE_GROUND_INIT:
		if ((uint32_t)(now_ms - _state.phase_started_ms) >=
		    GROUND_STABILIZATION_MS) {
			_set_phase(FLIGHT_PHASE_THINGSAT_CONFIG, now_ms);
			event = FLIGHT_EVENT_SENSOR_CHECK_STARTED;
		}
		break;

	case FLIGHT_PHASE_THINGSAT_CONFIG:
		if (_sensor_test_passes(snapshot, data)) {
			if (!_state.sensor_stability_started) {
				_state.sensor_stability_started = true;
				_state.sensor_stable_since_ms = now_ms;
			}
			else if ((uint32_t)(now_ms - _state.sensor_stable_since_ms) >=
			         SENSOR_STABILITY_MS) {
				_state.sensor_stability_started = false;
				_set_phase(FLIGHT_PHASE_PEPS_CONFIG, now_ms);
				event = FLIGHT_EVENT_SENSORS_READY;
			}
		}
		else {
			_state.sensor_stability_started = false;
		}
		break;

	case FLIGHT_PHASE_PEPS_CONFIG:
		/* PEPS UART/protocol is not configured; do not send hardware commands. */
		snapshot->peps_config_skipped = true;
		_set_phase(FLIGHT_PHASE_PRELAUNCH_NOMINAL, now_ms);
		event = FLIGHT_EVENT_PEPS_SKIPPED;
		break;

	case FLIGHT_PHASE_PRELAUNCH_NOMINAL:
		if (!snapshot->measurements_valid ||
		    !snapshot->barometric_altitude_valid) {
			break;
		}
		if (!_state.ground_altitude_set) {
			_state.ground_altitude_m = _flight_altitude(snapshot);
			_state.previous_altitude_m = _state.ground_altitude_m;
			_state.previous_measurement_ms = now_ms;
			_state.ground_altitude_set = true;
			break;
		}
		else {
			float altitude_m = _flight_altitude(snapshot);
			uint32_t elapsed_ms = (uint32_t)(now_ms -
			                                 _state.previous_measurement_ms);
			float vertical_speed = 0.0f;
			if (elapsed_ms > 0) {
				vertical_speed =
					(altitude_m - _state.previous_altitude_m) *
					1000.0f /
					(float)elapsed_ms;
			}
			_state.previous_altitude_m = altitude_m;
			_state.previous_measurement_ms = now_ms;

			if ((altitude_m - _state.ground_altitude_m) >=
			    TAKEOFF_ALTITUDE_DELTA_M &&
			    vertical_speed > TAKEOFF_VERTICAL_SPEED_M_S) {
				_state.launch_timestamp_ms = now_ms;
				_state.launch_timer_started = true;
				_set_phase(FLIGHT_PHASE_ASCENT, now_ms);
				event = FLIGHT_EVENT_TAKEOFF;
			}
		}
		break;

	case FLIGHT_PHASE_ASCENT:
		if (_state.launch_timer_started) {
			uint32_t flight_time_ms =
				(uint32_t)(now_ms - _state.launch_timestamp_ms);
			if (((flight_time_ms >= PASSIVATION_MIN_FLIGHT_MS) &&
			     snapshot->measurements_valid &&
			     snapshot->barometric_altitude_valid &&
			     ((_flight_altitude(snapshot) -
			       _state.ground_altitude_m) >=
			      PASSIVATION_ALTITUDE_M)) ||
			    (flight_time_ms >= PASSIVATION_TIMEOUT_MS)) {
				snapshot->passivation_required = true;
				snapshot->passivation_executed = false;
				_set_phase(FLIGHT_PHASE_DESCENT, now_ms);
				event = FLIGHT_EVENT_PASSIVATION_REQUIRED;
			}
		}
		break;

	case FLIGHT_PHASE_DESCENT:
		if (data->bme_valid && data->imu_valid &&
		    data->pressure_hpa > 900.0f) {
			float accel_norm_sq =
				data->accel_x_m_s2 * data->accel_x_m_s2 +
				data->accel_y_m_s2 * data->accel_y_m_s2 +
				data->accel_z_m_s2 * data->accel_z_m_s2;
			if (accel_norm_sq >= 72.25f && accel_norm_sq <= 132.25f) {
				_set_phase(FLIGHT_PHASE_LANDING, now_ms);
				event = FLIGHT_EVENT_LANDED;
			}
		}
		break;

	case FLIGHT_PHASE_PASSIVATION_SEQUENCE:
		// TODO
	case FLIGHT_PHASE_LANDING:
		break;
	}

	if (_state.launch_timer_started) {
		snapshot->elapsed_s =
			(uint32_t)(now_ms - _state.launch_timestamp_ms) / 1000U;
	}

	_set_event(event);
	mutex_unlock(&_state_mutex);
	return event;
}

void flight_plan_get_snapshot(flight_plan_snapshot_t *snapshot)
{
	if (snapshot == NULL) {
		return;
	}

	mutex_lock(&_state_mutex);
	*snapshot = _state.snapshot;
	mutex_unlock(&_state_mutex);
}

uint32_t flight_plan_sample_period_seconds(void)
{
	mutex_lock(&_state_mutex);
	uint32_t period = (_state.snapshot.phase == FLIGHT_PHASE_LANDING)
		? LANDING_POLL_PERIOD_SECONDS : NOMINAL_POLL_PERIOD_SECONDS;
	mutex_unlock(&_state_mutex);
	return period;
}

const char *flight_plan_phase_name(flight_phase_t phase)
{
	switch (phase) {
	case FLIGHT_PHASE_GROUND_INIT: return "GROUND_INIT";
	case FLIGHT_PHASE_THINGSAT_CONFIG: return "THINGSAT_CONFIG";
	case FLIGHT_PHASE_PEPS_CONFIG: return "PEPS_CONFIG";
	case FLIGHT_PHASE_PRELAUNCH_NOMINAL: return "PRELAUNCH_NOMINAL";
	case FLIGHT_PHASE_ASCENT: return "ASCENT";
	case FLIGHT_PHASE_PASSIVATION_SEQUENCE: return "PASSIVATION_SEQUENCE";
	case FLIGHT_PHASE_DESCENT: return "DESCENT";
	case FLIGHT_PHASE_LANDING: return "LANDING";
	default: return "UNKNOWN";
	}
}

const char *flight_plan_event_name(flight_event_t event)
{
	switch (event) {
	case FLIGHT_EVENT_NONE: return "NONE";
	case FLIGHT_EVENT_SENSOR_CHECK_STARTED: return "SENSOR_CHECK_STARTED";
	case FLIGHT_EVENT_SENSORS_READY: return "SENSORS_READY";
	case FLIGHT_EVENT_PEPS_SKIPPED: return "PEPS_SKIPPED";
	case FLIGHT_EVENT_TAKEOFF: return "TAKEOFF";
	case FLIGHT_EVENT_PASSIVATION_REQUIRED: return "PASSIVATION_REQUIRED";
	case FLIGHT_EVENT_LANDED: return "LANDED";
	default: return "UNKNOWN";
	}
}
