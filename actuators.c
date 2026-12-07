#include "actuators.h"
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
