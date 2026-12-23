CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wshadow -pedantic -I..
DEPFLAGS := -MMD -MP
BUILD_DIR := build

CORE_OBJS := \
	$(BUILD_DIR)/fsm.o \
	$(BUILD_DIR)/pomodoro.o \
	$(BUILD_DIR)/telemetry.o \
	$(BUILD_DIR)/sensors.o \
	$(BUILD_DIR)/actuators.o

TEST_BINS := \
	$(BUILD_DIR)/test_baseline \
	$(BUILD_DIR)/test_scheduler \
	$(BUILD_DIR)/test_posture \
	$(BUILD_DIR)/test_lighting \
	$(BUILD_DIR)/test_pomodoro \
	$(BUILD_DIR)/test_sleep

.PHONY: all test clean
.SECONDARY:

all: test

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: ../%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(BUILD_DIR)/test_scheduler: $(BUILD_DIR)/test_scheduler.o $(BUILD_DIR)/scheduler.o | $(BUILD_DIR)
	$(CC) $^ -o $@

$(BUILD_DIR)/test_posture: $(BUILD_DIR)/test_posture.o $(BUILD_DIR)/echo_capture.o $(CORE_OBJS) | $(BUILD_DIR)
	$(CC) $^ -o $@

$(BUILD_DIR)/test_%: $(BUILD_DIR)/test_%.o $(CORE_OBJS) | $(BUILD_DIR)
	$(CC) $^ -o $@

test: $(TEST_BINS)
	./$(BUILD_DIR)/test_baseline
	./$(BUILD_DIR)/test_scheduler
	./$(BUILD_DIR)/test_posture
	./$(BUILD_DIR)/test_lighting
	./$(BUILD_DIR)/test_pomodoro
	./$(BUILD_DIR)/test_sleep

clean:
	rm -rf $(BUILD_DIR)

-include $(wildcard $(BUILD_DIR)/*.d)
