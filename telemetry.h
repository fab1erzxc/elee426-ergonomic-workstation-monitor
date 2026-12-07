#ifndef TELEMETRY_H
#define TELEMETRY_H

#include "types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Return the canonical UART telemetry name for a SystemState_t value.
 */
const char *telemetry_state_name(SystemState_t state);

/**
 * Format the periodic UART telemetry line:
 *   TICK=<ms>,STATE=<name>,DIST=<cm>,LUX_ADC=<val>,PWM=<pct>,TMR=<sec>
 * Returns number of characters written (excluding NUL), or -1 on invalid args.
 */
int telemetry_format_uart_status(char *buf,
                                 size_t buf_size,
                                 uint32_t tick_ms,
                                 SystemState_t state,
                                 uint16_t dist_cm,
                                 uint16_t lux_adc,
                                 uint8_t pwm_pct,
                                 uint32_t timer_sec);

/**
 * Format the two 16-character LCD rows (requires line_size >= 17).
 * Returns 0 on success, -1 on invalid buffers/size.
 */
int telemetry_format_lcd(char *line1,
                         char *line2,
                         size_t line_size,
                         SystemState_t state,
                         uint32_t timer_sec,
                         uint16_t dist_cm,
                         uint8_t pwm_pct);

#ifdef __cplusplus
}
#endif

#endif /* TELEMETRY_H */
