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
 * PEPS telemetry polling on UART 0 (Th <-- UART 0 --> PEPS).
 * Disabled by default: UART 0 is the stdio UART unless stdio_null is used,
 * and the PEPS start-up sequence is owned by the flight plan.
 */
#ifndef PEPS_TELEMETRY_POLL_ENABLE
#define PEPS_TELEMETRY_POLL_ENABLE	0
#endif
/* Test : simulated PEPS data instead of the PEPS link (Makefile.mission.mk) */
#ifndef PEPS_TEST_DATA
#define PEPS_TEST_DATA				0
#endif
#ifndef PEPS_UART_DEV
#define PEPS_UART_DEV				UART_DEV(0)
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

static char sensor_poll_stack[THREAD_STACKSIZE_MAIN];

// SENSORS
bme680_t dev;
mcp9808_t mcp;
mpu6050_t imu;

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

	while (1) {
		puts("\nINFO: Sensor measurements");

		flight_sensor_data_t sample = { 0 };
		bme680_protoseed_data_t bme_data;
		mpu6050_data_t imu_data;
		int32_t mcp_temperature_centi_c;

		if (bme680_protoseed_read(&dev, &bme_data) == 0) {
			sample.bme_valid = true;
			sample.pressure_hpa = bme_data.pressure_hpa;
			sample.temperature_c = bme_data.temperature_c;
			data_hub_update_bme(bme_data.temperature_c, bme_data.pressure_hpa,
					    bme_data.humidity_pct);
			print_bme(&bme_data);
		}
		else {
			puts("BME680 : erreur lecture");
		}

		if (mcp9808_read_centi_c(&mcp, &mcp_temperature_centi_c) == 0) {
			data_hub_update_mcp(mcp_temperature_centi_c);
			print_mcp(mcp_temperature_centi_c);
		}
		else {
			puts("MCP9808 : erreur lecture I2C");
		}

		if (mpu6050_read(&imu, &imu_data) == 0) {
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
		else {
			puts("Erreur lecture I2C MPU-6050");
		}

#if PEPS_TEST_DATA == 1
		/* Test : simulated PEPS data (agreed 30-byte format) */
		data_hub_update_peps_test();
#elif PEPS_TELEMETRY_POLL_ENABLE == 1
		peps_telemetry_t peps_tm;
		if (peps_request_telemetry(&peps_tm)) {
			data_hub_update_peps(&peps_tm);
		}
		else {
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

int init_all_sensors_mission(void) {
	puts("\n=== INIT MODULE BME680_PROTOSEED (CALIBRATION TEMPERATURE) ===");

    if (bme680_protoseed_init(&dev) != BME680_OK) {
        puts("Init error BME680 (0x76)");
        return -1;
    }
    printf("Calib T (via MCP9808) : %+.2f deg C\n",
           (double)bme680_protoseed_get_temp_offset());


	
    puts("\n=== INIT TEMPERATURE SENSOR MCP9808 (0x18) ===");

    if (mcp9808_init(&mcp, I2C_DEV(0), MCP9808_ADDR) == 0) {
        puts("MCP9808 identifie (Manuf=0x0054, Dev=0x0400)");
    } else {
        puts("Init error MCP9808 (0x18)");
		return -1;
    }


	puts("\n=== INIT MPU-6050 : ACCEL (m/s2) & GYRO (deg and deg/s) ===");

	uint8_t who_am_i = 0;

    if (mpu6050_init(&imu, I2C_DEV(0), MPU6050_ADDR, &who_am_i) == 0) {
        printf("MPU-6050 detected ! WHO_AM_I = 0x%02X\n", who_am_i);
    } else {
        printf("Erreur init MPU-6050 (addr=0x%02X)\n", MPU6050_ADDR);
		return -1;
    }

	return 0;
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
	bool sensors_initialized = (init_all_sensors_mission() == 0);
	if (!sensors_initialized) {
		puts("ERROR: Sensor initialization failed; flight-plan sampling is disabled");
	}


#if ZOI_ENABLE == 1
	zoi_init();
#endif

#if PEPS_TELEMETRY_POLL_ENABLE == 1
	if (peps_link_init(PEPS_UART_DEV) != 0) {
		puts("ERROR: PEPS link initialization failed");
	}
#endif

	if (sensors_initialized) {
		puts("INFO: Initial altitude calibration: keep the device stationary "
		     "for the first four sensor samples");
		start_sensor_polling();
	}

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
