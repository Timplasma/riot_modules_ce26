APPLICATION = test_bme680
BOARD ?= nucleo-l432kc-protoseed
RIOTBASE ?= $(HOME)/github/RIOT-OS/RIOT

EXTERNAL_BOARD_DIRS += $(CURDIR)/../../boards
EXTERNAL_MODULE_DIRS += $(CURDIR)/../../modules

USEMODULE += bme680_protoseed
USEMODULE += printf_float

CFLAGS += -DBME680_PARAM_I2C_ADDR=0x76
CFLAGS += -DBME680_FLOAT_POINT_COMPENSATION

include $(RIOTBASE)/Makefile.include
