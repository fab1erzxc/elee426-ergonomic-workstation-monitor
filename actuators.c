#include "actuators.h"
#include "config.h"
#include <stddef.h>

void actuators_init_outputs(SystemOutputs_t *out) {
    if (out == NULL) {
        return;
    }

    out->lamp_pwm_pct = 0U;
    out->green_led = true;
    out->red_led = false;
    out->buzzer_active = false;
    out->lcd_backlight = true;
}

uint8_t actuators_clamp_pwm_pct(uint16_t pct) {
    return (pct > 100U) ? 100U : (uint8_t)pct;
}

bool actuators_posture_double_beep_active(uint32_t elapsed_ms) {
    uint32_t phase_ms = elapsed_ms % POSTURE_BEEP_PERIOD_MS;
    return (phase_ms < POSTURE_BEEP_PULSE_MS) ||
           (phase_ms >= POSTURE_BEEP2_START_MS &&
            phase_ms < (POSTURE_BEEP2_START_MS + POSTURE_BEEP_PULSE_MS));
}
