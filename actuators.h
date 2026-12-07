#ifndef ACTUATORS_H
#define ACTUATORS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize SystemOutputs_t to safe awake idle defaults (green LED on, lamp 0%).
 */
void actuators_init_outputs(SystemOutputs_t *out);

/**
 * Clamp a PWM percentage to [0, 100].
 */
uint8_t actuators_clamp_pwm_pct(uint16_t pct);

/**
 * Return true during the active pulses of the posture-warning double-beep
 * cadence (two short pulses every 5000 ms, tolerant to control-tick jitter).
 */
bool actuators_posture_double_beep_active(uint32_t elapsed_ms);

/**
 * Map smoothed 12-bit LDR ADC reading to target lamp PWM percentage [0, 100].
 * Wokwi's wokwi-photoresistor-sensor pulls AO toward GND in bright light
 * and toward VCC in darkness, so lower ADC yields 0% and higher ADC yields 100%
 * (inverse relative to ambient room lux).
 */
uint8_t actuators_lux_adc_to_pwm_pct(uint16_t lux_adc);

/**
 * Apply +/- LAMP_HYSTERESIS_PCT deadband around current_target_pct while
 * still allowing exact 0% and 100% endpoints to be reached.
 */
uint8_t actuators_apply_pwm_deadband(uint8_t current_target_pct, uint8_t raw_target_pct);

/**
 * Slew-limit current_pct toward target_pct by at most max_step_pct per step.
 */
uint8_t actuators_slew_limit_pwm(uint8_t current_pct, uint8_t target_pct, uint8_t max_step_pct);

#ifdef __cplusplus
}
#endif

#endif /* ACTUATORS_H */
