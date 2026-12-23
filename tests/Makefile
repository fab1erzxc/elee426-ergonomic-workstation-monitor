CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wshadow -pedantic -I..
BUILD_DIR := build
CORE_SRCS := ../fsm.c ../telemetry.c ../sensors.c ../actuators.c

.PHONY: all test clean

all: test

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/test_baseline: test_baseline.c $(CORE_SRCS) test_runner.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_baseline.c $(CORE_SRCS) -o $@

$(BUILD_DIR)/test_scheduler: test_scheduler.c ../scheduler.c ../scheduler.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_scheduler.c ../scheduler.c -o $@

$(BUILD_DIR)/test_posture: test_posture.c $(CORE_SRCS) test_runner.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_posture.c $(CORE_SRCS) -o $@

$(BUILD_DIR)/test_lighting: test_lighting.c $(CORE_SRCS) test_runner.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_lighting.c $(CORE_SRCS) -o $@

$(BUILD_DIR)/test_pomodoro: test_pomodoro.c $(CORE_SRCS) test_runner.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_pomodoro.c $(CORE_SRCS) -o $@

$(BUILD_DIR)/test_sleep: test_sleep.c $(CORE_SRCS) test_runner.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) test_sleep.c $(CORE_SRCS) -o $@

test: $(BUILD_DIR)/test_baseline $(BUILD_DIR)/test_scheduler $(BUILD_DIR)/test_posture $(BUILD_DIR)/test_lighting $(BUILD_DIR)/test_pomodoro $(BUILD_DIR)/test_sleep
	./$(BUILD_DIR)/test_baseline
	./$(BUILD_DIR)/test_scheduler
	./$(BUILD_DIR)/test_posture
	./$(BUILD_DIR)/test_lighting
	./$(BUILD_DIR)/test_pomodoro
	./$(BUILD_DIR)/test_sleep

clean:
	rm -rf $(BUILD_DIR)
