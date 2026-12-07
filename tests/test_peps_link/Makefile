APPLICATION = test_peps_link
BOARD ?= nucleo-l432kc-protoseed
RIOTBASE ?= $(HOME)/github/RIOT-OS/RIOT

EXTERNAL_BOARD_DIRS += $(CURDIR)/../../boards
EXTERNAL_MODULE_DIRS += $(CURDIR)/../../modules

FEATURES_REQUIRED += periph_uart
USEMODULE += ztimer
USEMODULE += ztimer_msec
USEMODULE += ringbuffer

CFLAGS += -I$(CURDIR)/../../apps/basic_mission
SRC += $(CURDIR)/../../apps/basic_mission/peps_link.c

include $(RIOTBASE)/Makefile.include
