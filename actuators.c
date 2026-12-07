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

uint8_t actuators_lux_adc_to_pwm_pct(uint16_t lux_adc) {
    if (lux_adc <= LUX_ADC_BRIGHT_MIN) {
        return 0U;
    }
    if (lux_adc >= LUX_ADC_DARK_MAX) {
        return 100U;
    }

    uint32_t span = (uint32_t)(LUX_ADC_DARK_MAX - LUX_ADC_BRIGHT_MIN);
    uint32_t offset = (uint32_t)(lux_adc - LUX_ADC_BRIGHT_MIN);
    return (uint8_t)((offset * 100U + (span / 2U)) / span);
}

uint8_t actuators_apply_pwm_deadband(uint8_t current_target_pct, uint8_t raw_target_pct) {
    uint8_t cur = actuators_clamp_pwm_pct(current_target_pct);
    uint8_t raw = actuators_clamp_pwm_pct(raw_target_pct);

    if (raw == 0U || raw == 100U) {
        return raw;
    }

    uint8_t diff = (raw >= cur) ? (uint8_t)(raw - cur) : (uint8_t)(cur - raw);
    return (diff <= LAMP_HYSTERESIS_PCT) ? cur : raw;
}

uint8_t actuators_slew_limit_pwm(uint8_t current_pct, uint8_t target_pct, uint8_t max_step_pct) {
    uint8_t cur = actuators_clamp_pwm_pct(current_pct);
    uint8_t tgt = actuators_clamp_pwm_pct(target_pct);
    uint8_t diff = (tgt > cur) ? (uint8_t)(tgt - cur) : (uint8_t)(cur - tgt);
    uint8_t step = (diff > max_step_pct) ? max_step_pct : diff;

    return (tgt > cur) ? (uint8_t)(cur + step) : (uint8_t)(cur - step);
}
