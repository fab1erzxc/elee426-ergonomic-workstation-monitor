CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -pedantic -I..
BUILD_DIR := build
CORE_SRCS := ../fsm.c ../telemetry.c ../sensors.c ../actuators.c ../scheduler.c

.PHONY: all test clean

all: test

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/test_baseline: test_baseline.c $(CORE_SRCS) test_runner.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_baseline.c $(CORE_SRCS) -o $@

$(BUILD_DIR)/test_scheduler: test_scheduler.c ../scheduler.c ../scheduler.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_scheduler.c ../scheduler.c -o $@

test: $(BUILD_DIR)/test_baseline $(BUILD_DIR)/test_scheduler
	./$(BUILD_DIR)/test_baseline
	./$(BUILD_DIR)/test_scheduler

clean:
	rm -rf $(BUILD_DIR)
