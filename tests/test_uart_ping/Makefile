APPLICATION = test_uart_ping
BOARD ?= nucleo-l432kc-protoseed
RIOTBASE ?= $(HOME)/github/RIOT-OS/RIOT

EXTERNAL_BOARD_DIRS += $(CURDIR)/../../boards
EXTERNAL_MODULE_DIRS += $(CURDIR)/../../modules

FEATURES_REQUIRED += periph_uart
USEMODULE += ztimer
USEMODULE += ztimer_msec
USEMODULE += tsrb
USEMODULE += stdio_uart

include $(RIOTBASE)/Makefile.include
