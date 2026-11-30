APPLICATION = test_mcp9808
BOARD ?= nucleo-l432kc-protoseed
RIOTBASE ?= $(HOME)/github/RIOT-OS/RIOT

EXTERNAL_BOARD_DIRS += $(CURDIR)/../../boards
EXTERNAL_MODULE_DIRS += $(CURDIR)/../../modules

USEMODULE += mcp9808
USEMODULE += ztimer
USEMODULE += ztimer_msec

include $(RIOTBASE)/Makefile.include
