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

#ifdef __cplusplus
}
#endif

#endif /* ACTUATORS_H */
