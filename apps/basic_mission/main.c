/*
 Basic Mission
 Copyright (c) 2021-2025 UGA CSUG LIG

 Unless required by applicable law or agreed to in writing, this
 software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 CONDITIONS OF ANY KIND, either express or implied.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <math.h>
//#include "riotbuild.h"

#include "thread.h"

// enable to start to gateway
#ifndef LGW_AUTOSTART_ENABLE
#define LGW_AUTOSTART_ENABLE 1
#endif


#if ENABLE_WDT_ZTIMER == 1
#include "wdt_ztimer.h"
#endif

#include "shell.h"

#include "lgw_cmd.h"
#include "repeat.h"
#include "endpoints.h"
#include "mission.h"
#include "ztimer.h"

#include "clean_sensor_print.h"
#include "flight_plan.h"

#if GPS_UART_ENABLE == 1
#include "gps_uart.h"
#include "parse_nmea.h"
#endif

#include "git_utils.h"
#include "data_hub.h"

/*
 * PEPS telemetry polling on UART 1 (Th <-- UART 1 --> PEPS ; the Raspberry Pi
 * is on UART 0). UART 1 is also the UART of the GNSS module in UART mode :
 * the GNSS must be read over I2C (GPS_I2C_ENABLE=1, checked by the Makefile).
 * Disabled by default: the PEPS start-up sequence is owned by the flight plan.
 */
#ifndef PEPS_TELEMETRY_POLL_ENABLE
#define PEPS_TELEMETRY_POLL_ENABLE	0
#endif
/* Test : simulated PEPS data instead of the PEPS link (Makefile.mission.mk) */
#ifndef PEPS_TEST_DATA
#define PEPS_TEST_DATA				0
#endif
#ifndef PEPS_UART_DEV
#define PEPS_UART_DEV				UART_DEV(1)
#endif
#if PEPS_TELEMETRY_POLL_ENABLE == 1
#include "peps_link.h"
#endif
#include "board.h"
#include "i2c_scan.h"

#if ZOI_ENABLE == 1
#include "zoi.h"
#endif

// SENSORS FOR THE MISSION
#include "../../modules/bme680_protoseed/include/bme680_protoseed.h"
#include "../../modules/mpu6050/include/mpu6050.h"
#include "../../modules/mcp9808/include/mcp9808.h"

#define GPS_FIX_MAX_AGE_SECONDS 5U

/*
 * A failing sensor (absent at boot, or N read errors in a row) is set
 * "not ready": it is no longer read and its fields are sent as "not
 * available" (data_hub_report_error). Its initialization is tried again every
 * SENSOR_REINIT_PERIOD samples. The other sensors, the GNSS and the flight
 * plan keep running.
 */
#ifndef SENSOR_MAX_READ_ERRORS
#define SENSOR_MAX_READ_ERRORS	3U
#endif
#ifndef SENSOR_REINIT_PERIOD
#define SENSOR_REINIT_PERIOD	6U
#endif

static char sensor_poll_stack[THREAD_STACKSIZE_MAIN];

// SENSORS
bme680_t dev;
mcp9808_t mcp;
mpu6050_t imu;

typedef struct {
	bool ready;				/* initialized, read at each sample */
	uint8_t read_errors;	/* read errors in a row */
} sensor_state_t;

static sensor_state_t _bme_state;
static sensor_state_t _mcp_state;
static sensor_state_t _imu_state;

static bool init_bme(void);
static bool init_mcp(void);
static bool init_imu(void);

/* Called before each read : tries again to initialize a sensor not ready */
static bool sensor_available(sensor_state_t *s, bool (*init)(void), uint32_t sample)
{
	if (!s->ready && (sample % SENSOR_REINIT_PERIOD) == 0) {
		s->ready = init();
		s->read_errors = 0;
	}
	return s->ready;
}

/* Called after each read : a sensor is set not ready after N errors in a row */
static void sensor_read_done(sensor_state_t *s, bool ok, data_hub_source_t source,
			     const char *name)
{
	if (ok) {
		s->read_errors = 0;
		return;
	}
	data_hub_report_error(source);
	if (!s->ready) {
		printf("%s : absent, valeurs \"non disponible\" envoyees\n", name);
		return;
	}
	printf("%s : erreur lecture\n", name);
	if (++s->read_errors >= SENSOR_MAX_READ_ERRORS) {
		printf("%s : %u erreurs de suite, reinitialisation\n", name,
		       (unsigned)s->read_errors);
		s->ready = false;
	}
}

static void print_gnss_measurements(void)
{
#if GPS_UART_ENABLE == 1
	if (!gps_get_fix()) {
		printf("INFO: GNSS no fix (last fix %u seconds ago)\n",
		       gps_get_seconds_since_last_fix());
		return;
	}

	float latitude;
	float longitude;
	float altitude = 0.0f;
	if (gps_get_position(&latitude, &longitude, &altitude)) {
		printf("INFO: GNSS latitude=%.6f, longitude=%.6f",
		       latitude, longitude);
		if (!isnan(altitude)) {
			printf(", altitude=%.1f m", altitude);
		}
		puts("");
	}
	else {
		puts("WARN: GNSS position unavailable");
	}

	float speed_kph;
	float true_track_degrees;
	if (gps_get_speed_direction(&speed_kph, &true_track_degrees)) {
		printf("INFO: GNSS speed=%.1f km/h, track=%.0f degrees\n",
		       speed_kph, true_track_degrees);
	}

	int fix_quality;
	int satellites_tracked;
	if (gps_get_quality(&fix_quality, &satellites_tracked)) {
		printf("INFO: GNSS fix_quality=%d, satellites=%d\n",
		       fix_quality, satellites_tracked);
	}
#endif
}

static void *sensor_poll_thread(void *arg)
{
	(void)arg;
	uint32_t sample_count = 0;

	while (1) {
		puts("\nINFO: Sensor measurements");

		flight_sensor_data_t sample = { 0 };
		bme680_protoseed_data_t bme_data;
		mpu6050_data_t imu_data;
		int32_t mcp_temperature_centi_c;
		bool ok;

		ok = sensor_available(&_bme_state, init_bme, sample_count) &&
		     bme680_protoseed_read(&dev, &bme_data) == 0;
		if (ok) {
			sample.bme_valid = true;
			sample.pressure_hpa = bme_data.pressure_hpa;
			sample.temperature_c = bme_data.temperature_c;
			data_hub_update_bme(bme_data.temperature_c, bme_data.pressure_hpa,
					    bme_data.humidity_pct);
			print_bme(&bme_data);
		}
		sensor_read_done(&_bme_state, ok, DATA_HUB_BME, "BME680");

		ok = sensor_available(&_mcp_state, init_mcp, sample_count) &&
		     mcp9808_read_centi_c(&mcp, &mcp_temperature_centi_c) == 0;
		if (ok) {
			data_hub_update_mcp(mcp_temperature_centi_c);
			print_mcp(mcp_temperature_centi_c);
		}
		sensor_read_done(&_mcp_state, ok, DATA_HUB_MCP, "MCP9808");

		ok = sensor_available(&_imu_state, init_imu, sample_count) &&
		     mpu6050_read(&imu, &imu_data) == 0;
		if (ok) {
			sample.imu_valid = true;
			sample.accel_x_m_s2 = (float)imu_data.ax_cms2 / 100.0f;
			sample.accel_y_m_s2 = (float)imu_data.ay_cms2 / 100.0f;
			sample.accel_z_m_s2 = (float)imu_data.az_cms2 / 100.0f;
			const int32_t accel_cms2[3] = { imu_data.ax_cms2, imu_data.ay_cms2,
							imu_data.az_cms2 };
			const int32_t gyro_ddps[3] = { imu_data.gx_ddeg, imu_data.gy_ddeg,
						       imu_data.gz_ddeg };
			data_hub_update_imu(accel_cms2, gyro_ddps);
			print_mpu(&imu_data);
		}
		sensor_read_done(&_imu_state, ok, DATA_HUB_IMU, "MPU-6050");
		sample_count++;

#if PEPS_TELEMETRY_POLL_ENABLE == 1 && PEPS_TEST_DATA == 0
		peps_telemetry_t peps_tm;
		if (peps_request_telemetry(&peps_tm)) {
			data_hub_update_peps(&peps_tm);
		}
		else {
			data_hub_report_error(DATA_HUB_PEPS);
			puts("PEPS : pas de telemetrie");
		}
#endif

#if GPS_UART_ENABLE == 1
		if (gps_get_fix() &&
		    gps_get_seconds_since_last_fix() <= GPS_FIX_MAX_AGE_SECONDS) {
			sample.gps_fix_valid = true;
			float latitude;
			float longitude;
			float altitude;
			int fix_quality;
			int satellites_tracked;
			sample.gps_altitude_valid =
				gps_get_position(&latitude, &longitude, &altitude) &&
				gps_get_quality(&fix_quality, &satellites_tracked) &&
				fix_quality > 0 && satellites_tracked >= 4 &&
				isfinite(altitude);
			if (sample.gps_altitude_valid) {
				sample.gps_altitude_m = altitude;
			}
		}
#endif

		print_gnss_measurements();

		flight_event_t event =
			flight_plan_update(&sample, ztimer_now(ZTIMER_MSEC));
		flight_plan_snapshot_t snapshot;
		flight_plan_get_snapshot(&snapshot);
		if (event != FLIGHT_EVENT_NONE) {
			printf("FLIGHT event=%s phase=%s elapsed=%lu s\n",
			       flight_plan_event_name(event),
			       flight_plan_phase_name(snapshot.phase),
			       (unsigned long)snapshot.elapsed_s);
		}
		else if (snapshot.estimated_altitude_valid) {
			printf("FLIGHT phase=%s altitude_fusionnee=%+.1f m "
			       "(barometrique_relative=%+.1f m) elapsed=%lu s\n",
			       flight_plan_phase_name(snapshot.phase),
			       (double)snapshot.estimated_altitude_m,
			       (double)snapshot.barometric_altitude_m,
			       (unsigned long)snapshot.elapsed_s);
		}
		else if (snapshot.barometric_altitude_valid) {
			printf("FLIGHT phase=%s altitude_relative_barometrique=%+.1f m "
			       "(pas de reference GPS) elapsed=%lu s\n",
			       flight_plan_phase_name(snapshot.phase),
			       (double)snapshot.barometric_altitude_m,
			       (unsigned long)snapshot.elapsed_s);
		}
		else {
			printf("FLIGHT phase=%s altitude=unavailable elapsed=%lu s\n",
			       flight_plan_phase_name(snapshot.phase),
			       (unsigned long)snapshot.elapsed_s);
		}

		ztimer_sleep(ZTIMER_SEC, flight_plan_sample_period_seconds());
	}

	return NULL;
}

static void start_sensor_polling(void)
{
	kernel_pid_t pid = thread_create(sensor_poll_stack,
					 sizeof(sensor_poll_stack),
					 THREAD_PRIORITY_MAIN + 1,
					 0,
					 sensor_poll_thread,
					 NULL,
					 "sensor_poll");
	if (pid < 0) {
		puts("ERROR: Could not start sensor polling thread");
	}
	else {
		printf("INFO: Sensor polling started (period=%lu seconds)\n",
		       (unsigned long)flight_plan_sample_period_seconds());
	}
}

static bool init_bme(void)
{
	puts("\n=== INIT MODULE BME680_PROTOSEED (CALIBRATION TEMPERATURE) ===");

    if (bme680_protoseed_init(&dev) != BME680_OK) {
        puts("Init error BME680 (0x76)");
        return false;
    }
    printf("Calib T (via MCP9808) : %+.2f deg C\n",
           (double)bme680_protoseed_get_temp_offset());
	return true;
}

static bool init_mcp(void)
{
    puts("\n=== INIT TEMPERATURE SENSOR MCP9808 (0x18) ===");

    if (mcp9808_init(&mcp, I2C_DEV(0), MCP9808_ADDR) == 0) {
        puts("MCP9808 identifie (Manuf=0x0054, Dev=0x0400)");
		return true;
    }
    puts("Init error MCP9808 (0x18)");
	return false;
}

static bool init_imu(void)
{
	puts("\n=== INIT MPU-6050 : ACCEL (m/s2) & GYRO (deg and deg/s) ===");

	uint8_t who_am_i = 0;

    if (mpu6050_init(&imu, I2C_DEV(0), MPU6050_ADDR, &who_am_i) == 0) {
        printf("MPU-6050 detected ! WHO_AM_I = 0x%02X\n", who_am_i);
		return true;
    }
    printf("Erreur init MPU-6050 (addr=0x%02X)\n", MPU6050_ADDR);
	return false;
}

/*
 * Initializes every sensor, even when another one fails.
 * Returns the number of sensors that failed (0 = all ready).
 */
int init_all_sensors_mission(void) {
	_bme_state = (sensor_state_t){ .ready = init_bme() };
	_mcp_state = (sensor_state_t){ .ready = init_mcp() };
	_imu_state = (sensor_state_t){ .ready = init_imu() };

	return (_bme_state.ready ? 0 : 1) + (_mcp_state.ready ? 0 : 1) +
	       (_imu_state.ready ? 0 : 1);
}

#ifndef NO_SHELL
static const shell_command_t shell_commands[] = { { "git", "Show git info",
		git_cmd }, { "lgw", "LoRa gateway commands", lgw_cmd },

#if GPS_UART_ENABLE == 1
	{ "gps", "GPS commands", gps_cmd },
#endif

#if defined(MODULE_STTS751) || defined(STTS751_CORECELL_I2C_ADDR)
    { "temp", "Get the temperatures (Celsius)", sensors_get_all_temp },
#endif
		{ NULL, NULL, NULL } };
#endif


static void print_i2c(void) {
	// I2C scan
	for (int idx = 0; idx < (int) I2C_NUMOF; idx++) {
		(void) mission_i2c_scan(idx);
		(void) mission_i2c_scan_and_check(idx);
	}
}

int main(void) {


	puts("=========================================");
	puts("PEPS :: Basic Mission");
	puts("Copyright (c) 2021-2026 GINP UGA CSUG LIG");
	puts("=========================================");

	puts("\nBOARD:        " RIOT_BOARD "\n");

	puts("\nPEPS Mission - Commande entreprise 26\n");

#if PROD == 1
	puts("INFO: Production mode\n");
#else
	puts("INFO: Development mode\n");
#endif

#if ENABLE_WDT_ZTIMER == 1
	(void)start_wdt_ztimer();
#else
	puts("WARNING: No watchdog timer\n");
#endif

#if GPS_UART_ENABLE == 1
	puts("INFO: Starting the GNSS parsing ...");

#if GPS_I2C_ENABLE == 1
	// NMEA sentences are read over I2C (eg XA1110 at 0x10) instead of UART
	gps_i2c_start();
#else
	printf("GPS_UART_DEV: %d\n", GPS_UART_DEV);
	printf("GPS_BAUDRATE: %d\n", GPS_BAUDRATE);
	// gps_start(GPS_UART_DEV,GPS_UART_BAUDRATE);
	gps_start(GPS_UART_DEV, GPS_BAUDRATE);
#endif
#else
	puts("WARN: No GNSS module");
#endif

#if MESHTASTIC_ENABLE == 1
	puts("INFO: Meshtastic EU868 gateway configuration");
#elif MESHCORE_ENABLE == 1
	puts("INFO: MeshCore EU868 gateway configuration");
#elif CHIRPSTACK_MESH_ENABLE == 1
	puts("INFO: Chirpstack Mesh Relay is enabled");
#else
	puts("INFO: LoRaWAN EU868 gateway configuration");
#endif

	print_git();

	print_i2c();

	// Sensors sections
	flight_plan_init(ztimer_now(ZTIMER_MSEC));
	const int sensors_failed = init_all_sensors_mission();
	if (sensors_failed > 0) {
		printf("WARN: %d sensor(s) failed to start: their fields are sent as "
		       "\"not available\" and their start is retried; the other "
		       "sensors, the GNSS and the flight plan keep running\n",
		       sensors_failed);
	}


#if ZOI_ENABLE == 1
	zoi_init();
#endif

#if PEPS_TELEMETRY_POLL_ENABLE == 1
	if (peps_link_init(PEPS_UART_DEV) != 0) {
		puts("ERROR: PEPS link initialization failed");
	}
#endif

	puts("INFO: Initial altitude calibration: keep the device stationary "
	     "for the first four sensor samples");
	start_sensor_polling();

#if LGW_AUTOSTART_ENABLE == 1
	puts("INFO: Starting the gateway ...");

#if defined(MODULE_STTS751) || defined(STTS751_CORECELL_I2C_ADDR)
	lgw_cmd(1, (char*[]){"temp"});
#endif
	lgw_cmd(2, (char*[] ) { "lgw", "start" });
	lgw_cmd(2, (char*[] ) { "lgw", "eui" });
	lgw_cmd(2, (char*[] ) { "lgw", "freq_plan" });

	mission_info_print();
#endif


#ifndef ENDPOINT_DEVADDR
	puts("INFO: Set endpoint");
	set_endpoint();
#endif
#if INVOKE_CALLBACKS == 1
	puts("INFO: Set callback function for mission");
	pkt_period_cb = mission_period_cb;
	pkt_rx_cb = mission_rx_cb;
#endif

	puts("INFO: Repeating is on");
	basic_mission_repeat_enable(true);

	puts("INFO: Set filter on RX frames");
	basic_mission_filter(REPEAT_FILTER_DEVADDR_SUBNET,
			REPEAT_FILTER_DEVADDR_MASK);

	puts("INFO: Set filter on SNR threshold");
	basic_mission_snr_threshold(REPEAT_FILTER_SNR_THRESHOLD);

	puts("INFO: Starting listening ...");
	lgw_cmd(2, (char*[] ) { "lgw", "listen" });


#ifndef NO_SHELL

	/* start the shell */
	char line_buf[SHELL_DEFAULT_BUFSIZE];

	// TODO run commands
	// rtc gettime
	// tle

	//	shell_handle_input_line(shell_commands,"rtc gettime");
	shell_run(shell_commands, line_buf, SHELL_DEFAULT_BUFSIZE);

#endif

	return 0;
}
