#ifndef ECHO_CAPTURE_H
#define ECHO_CAPTURE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ECHO_CAP_IDLE = 0,
    ECHO_CAP_WAIT_RISING,
    ECHO_CAP_WAIT_FALLING,
    ECHO_CAP_DONE
} EchoCaptureState_t;

typedef struct {
    EchoCaptureState_t state;
    uint16_t rise_ticks;
    uint16_t pulse_us;
    uint8_t overflows;
    bool ready;
} EchoCapture_t;

/**
 * Initialize an EchoCapture_t instance in the idle state.
 */
void echo_capture_init(EchoCapture_t *cap);

/**
 * Arm capture for a new ultrasonic trigger cycle, discarding any previous
 * unread pulse and clearing overflow state.
 */
void echo_capture_arm(EchoCapture_t *cap);

/**
 * Record an echo pin edge at 16-bit 1 MHz counter value cnt_ticks.
 * Rejects pulses exceeding one full 16-bit counter wrap (>= 65536 us).
 */
void echo_capture_edge(EchoCapture_t *cap, bool pin_high, uint16_t cnt_ticks);

/**
 * Record one 16-bit timer counter overflow (65536 us).
 * Aborts an active high pulse on the second overflow so a stuck-high echo
 * cannot wrap around and spoof a valid measurement.
 */
void echo_capture_overflow(EchoCapture_t *cap);

/**
 * Consume a newly captured pulse width in microseconds.
 * Returns true and writes *pulse_us_out if a valid pulse was captured since
 * the last arm/take; returns false otherwise (preventing stale reads).
 */
bool echo_capture_take(EchoCapture_t *cap, uint16_t *pulse_us_out);

#ifdef __cplusplus
}
#endif

#endif /* ECHO_CAPTURE_H */
