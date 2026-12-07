CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic -O2
BUILD_DIR ?= /tmp/riot-flight-plan-tests

APP_DIR := ../../apps/basic_mission
CPPFLAGS += -Isupport -I$(APP_DIR)
TEST_NAMES := test_happy_path test_all_phases test_sensor_faults \
	test_takeoff_faults test_passivation test_landing test_time_wrap \
	test_api_edges test_gps_fusion
TEST_BINS := $(addprefix $(BUILD_DIR)/,$(TEST_NAMES))

.PHONY: all test clean

all: $(TEST_BINS)

test: all
	@failed=0; \
	for test in $(TEST_BINS); do \
		printf '\n=== %s ===\n' "$$(basename "$$test")"; \
		"$$test"; rc=$$?; \
		if [ $$rc -ne 0 ]; then failed=$$((failed + 1)); fi; \
	done; \
	printf '\nTest binaries: %s; failing scenarios: %s\n' \
		'$(words $(TEST_BINS))' "$$failed"; \
	test $$failed -eq 0

$(BUILD_DIR)/%: %.c support/test_common.h support/mutex.h \
		$(APP_DIR)/flight_plan.c $(APP_DIR)/flight_plan.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(APP_DIR)/flight_plan.c -o $@ -lm

clean:
	rm -f $(TEST_BINS)
