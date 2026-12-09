#include "echo_capture.h"
#include <stddef.h>

static void reset_capture(EchoCapture_t *cap, EchoCaptureState_t state) {
    cap->state = state;
    cap->rise_ticks = 0U;
    cap->pulse_us = 0U;
    cap->overflows = 0U;
    cap->ready = false;
}

void echo_capture_init(EchoCapture_t *cap) {
    if (cap == NULL) {
        return;
    }

    reset_capture(cap, ECHO_CAP_IDLE);
}

void echo_capture_arm(EchoCapture_t *cap) {
    if (cap == NULL) {
        return;
    }

    reset_capture(cap, ECHO_CAP_WAIT_RISING);
}

void echo_capture_edge(EchoCapture_t *cap, bool pin_high, uint16_t cnt_ticks) {
    if (cap == NULL) {
        return;
    }

    if (pin_high && cap->state == ECHO_CAP_WAIT_RISING) {
        cap->rise_ticks = cnt_ticks;
        cap->overflows = 0U;
        cap->state = ECHO_CAP_WAIT_FALLING;
    } else if (!pin_high && cap->state == ECHO_CAP_WAIT_FALLING) {
        bool wrapped_full_counter = (cap->overflows == 1U && cnt_ticks >= cap->rise_ticks);
        if (!wrapped_full_counter) {
            cap->pulse_us = (uint16_t)(cnt_ticks - cap->rise_ticks);
            cap->ready = true;
        }
        cap->state = ECHO_CAP_DONE;
    }
}

void echo_capture_overflow(EchoCapture_t *cap) {
    if (cap == NULL || cap->state != ECHO_CAP_WAIT_FALLING) {
        return;
    }

    cap->overflows++;
    if (cap->overflows > 1U) {
        /* Echo stayed high >= 2 timer wraps; abort so wrap cannot spoof a pulse. */
        cap->state = ECHO_CAP_IDLE;
    }
}

bool echo_capture_take(EchoCapture_t *cap, uint16_t *pulse_us_out) {
    if (cap == NULL || pulse_us_out == NULL || !cap->ready) {
        return false;
    }

    *pulse_us_out = cap->pulse_us;
    cap->ready = false;
    return true;
}
