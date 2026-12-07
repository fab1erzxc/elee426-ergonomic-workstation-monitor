#ifndef TELEMETRY_H
#define TELEMETRY_H

#include "config.h"
#include "types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char line1[LCD_COLS + 1U];
    char line2[LCD_COLS + 1U];
    bool backlight;
} LcdRenderCache_t;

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
                                 const SystemContext_t *ctx,
                                 const SensorData_t *sensors);

/**
 * Format the two 16-character LCD rows (requires line_size >= 17).
 * Returns 0 on success, -1 on invalid buffers/size.
 */
int telemetry_format_lcd(char *line1,
                         char *line2,
                         size_t line_size,
                         const SystemContext_t *ctx,
                         const SensorData_t *sensors);

#ifdef __cplusplus
}
#endif

#endif /* TELEMETRY_H */
