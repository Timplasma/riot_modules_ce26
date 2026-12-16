APPLICATION = test_peps_shell
BOARD ?= nucleo-l432kc-protoseed
RIOTBASE ?= $(HOME)/github/RIOT-OS/RIOT

EXTERNAL_BOARD_DIRS += $(CURDIR)/../../boards
EXTERNAL_MODULE_DIRS += $(CURDIR)/../../modules

FEATURES_REQUIRED += periph_uart
USEMODULE += shell
USEMODULE += ztimer
USEMODULE += ztimer_msec
USEMODULE += tsrb

include $(RIOTBASE)/Makefile.include
