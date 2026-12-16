#
# Test : TELEMETRY v2 and STAT v2 transmission with SIMULATED data of every
# source (GNSS, BME680, MPU6050, MCP9808, PEPS, flight plan).
#
# No sensor is needed: only the gateway (WM1302) and the Nucleo board.
# The frames are built and sent by the mission code of apps/basic_mission.
#
APPLICATION = test_telemetry_v2

BOARD ?= nucleo-l432kc-protoseed
RIOTBASE ?= ${HOME}/thingsat_dev/RIOT

MISSION_DIR := $(abspath $(CURDIR)/../../apps/basic_mission)

EXTERNAL_BOARD_DIRS ?= $(CURDIR)/../../boards
EXTERNAL_MODULE_DIRS += $(CURDIR)/../../modules

DEVELHELP ?= 1
QUIET ?= 1

# -----------------------------
# Board : same configuration as apps/basic_mission
# -----------------------------
ifneq (,$(filter nucleo-l432kc nucleo-l432kc-inisat nucleo-l432kc-protoseed,$(BOARD)))
RAK5146_ON_NUCLEO32 = yes
CFLAGS += -DRAK5146_ON_NUCLEO32=1
endif

PROD ?= 0
CFLAGS += -DPROD=$(PROD)

USEMODULE += ztimer
USEMODULE += ztimer_sec
USEMODULE += ztimer_msec
USEMODULE += fmt
USEMODULE += printf_float

# -----------------------------
# Simulation
# -----------------------------
# Simulated time runs SIM_SPEEDUP times faster than real time
# (a 3 h flight lasts about 19 minutes with SIM_SPEEDUP=10)
SIM_SPEEDUP ?= 10
CFLAGS += -DSIM_SPEEDUP=$(SIM_SPEEDUP)

# Spreading factors of the flight (data link / robust link)
MISSION_TELEMETRY_SF ?= 9
MISSION_STAT_SF ?= 10

# One frame per minute : about 0.9 % of time on air at SF9 (1 % duty cycle)
PERIODIC_CALLBACK_IN_SEC ?= 60

# Transmit frequency (Hz). 0 = hop over the 8 channels of the gateway plan
# (867.1 to 868.5 MHz), as in flight : sdr_rx_lora.py listens to the 8 channels.
# One frequency only for a single-channel SDR test, e.g. 869525000
# (869.4-869.65 MHz sub-band : 10 % duty cycle).
SIM_TX_FREQ_HZ ?= 0
CFLAGS += -DSIM_TX_FREQ_HZ=$(SIM_TX_FREQ_HZ)UL

# Sensor faults (1 = on) : MCP9808 absent, MPU6050 failing 2 minutes out of 5,
# to check the "not available" values of the sensor block end to end
SIM_SENSOR_FAULTS ?= 0
CFLAGS += -DSIM_SENSOR_FAULTS=$(SIM_SENSOR_FAULTS)

# The simulation feeds the NMEA parser itself : no GNSS reader is started.
# GPS_I2C_ENABLE=1 only avoids allocating the unused UART reader buffers.
GPS_I2C_ENABLE = 1

# -----------------------------
# Mission configuration (radio, GNSS parser, endpoints, SF, flags)
# -----------------------------
include $(MISSION_DIR)/Makefile.debug.mk
include $(MISSION_DIR)/Makefile.lgw.mk
include $(MISSION_DIR)/Makefile.gnss.mk
include $(MISSION_DIR)/Makefile.mission.mk

CFLAGS += -I$(MISSION_DIR)

# Same as apps/basic_mission/Makefile : the GNSS and SX1302 modules contain
# debug print helpers that are unused in this configuration
CFLAGS += -Wno-unused-function

# -----------------------------
# Sources : the test main and the mission payload code
# -----------------------------
SRC += main.c
SRC += $(MISSION_DIR)/telemetry.c
SRC += $(MISSION_DIR)/data_hub.c
SRC += $(MISSION_DIR)/common_payload.c
SRC += $(MISSION_DIR)/flight_plan.c
SRC += $(MISSION_DIR)/endpoints.c
SRC += $(MISSION_DIR)/stat.c

include $(RIOTBASE)/Makefile.include
