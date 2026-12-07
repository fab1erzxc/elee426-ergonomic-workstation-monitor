#include "telemetry.h"
#include "config.h"
#include <stdio.h>

typedef struct {
    const char *uart_name;
    const char *lcd_tag;
} StateLabel_t;

static const StateLabel_t STATE_LABELS[] = {
    [STATE_IDLE]            = { "IDLE",            "IDLE"     },
    [STATE_WORK_FOCUS]      = { "WORK_FOCUS",      "WORK"     },
    [STATE_POSTURE_WARNING] = { "POSTURE_WARNING", "POSTURE!" },
    [STATE_BREAK_TIME]      = { "BREAK_TIME",      "BREAK"    },
    [STATE_LOW_POWER_SLEEP] = { "LOW_POWER_SLEEP", "SLEEP"    }
};

static const StateLabel_t *lookup_state_label(SystemState_t state) {
    static const StateLabel_t unknown_label = { "UNKNOWN", "UNKNOWN" };
    size_t idx = (size_t)state;
    if (idx >= (sizeof(STATE_LABELS) / sizeof(STATE_LABELS[0]))) {
        return &unknown_label;
    }
    return &STATE_LABELS[idx];
}

const char *telemetry_state_name(SystemState_t state) {
    return lookup_state_label(state)->uart_name;
}

int telemetry_format_uart_status(char *buf,
                                 size_t buf_size,
                                 uint32_t tick_ms,
                                 const SystemContext_t *ctx,
                                 const SensorData_t *sensors) {
    if (buf == NULL || buf_size == 0U || ctx == NULL || sensors == NULL) {
        return -1;
    }

    return snprintf(buf,
                    buf_size,
                    "TICK=%lu,STATE=%s,DIST=%u,LUX_ADC=%u,PWM=%u,TMR=%lu",
                    (unsigned long)tick_ms,
                    telemetry_state_name(ctx->state),
                    (unsigned int)sensors->distance_cm,
                    (unsigned int)sensors->lux_adc,
                    (unsigned int)ctx->outputs.lamp_pwm_pct,
                    (unsigned long)ctx->timer_remaining_sec);
}

int telemetry_format_lcd(char *line1,
                         char *line2,
                         size_t line_size,
                         const SystemContext_t *ctx,
                         const SensorData_t *sensors) {
    if (line1 == NULL || line2 == NULL || line_size < (LCD_COLS + 1U) ||
        ctx == NULL || sensors == NULL) {
        return -1;
    }

    uint32_t mins_raw = ctx->timer_remaining_sec / 60U;
    unsigned int mins = (mins_raw > 99U) ? 99U : (unsigned int)mins_raw;
    unsigned int secs = (unsigned int)(ctx->timer_remaining_sec % 60U);
    unsigned int dist = (sensors->distance_cm > 999U) ? 999U : (unsigned int)sensors->distance_cm;
    unsigned int pwm = (ctx->outputs.lamp_pwm_pct > 100U) ? 100U : (unsigned int)ctx->outputs.lamp_pwm_pct;

    snprintf(line1, line_size, "%-8s %02u:%02u  ", lookup_state_label(ctx->state)->lcd_tag, mins, secs);
    snprintf(line2, line_size, "D:%03ucm L:%03u%%  ", dist, pwm);
    return 0;
}
