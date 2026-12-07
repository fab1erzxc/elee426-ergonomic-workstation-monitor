CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -pedantic -I..
BUILD_DIR := build
CORE_SRCS := ../fsm.c ../telemetry.c ../sensors.c ../actuators.c

.PHONY: all test clean

all: test

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/test_baseline: test_baseline.c $(CORE_SRCS) test_runner.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_baseline.c $(CORE_SRCS) -o $@

test: $(BUILD_DIR)/test_baseline
	./$(BUILD_DIR)/test_baseline

clean:
	rm -rf $(BUILD_DIR)
