#include "telemetry.h"
#include "config.h"
#include <stdio.h>

static const char *lcd_state_tag(SystemState_t state) {
    switch (state) {
        case STATE_IDLE:
            return "IDLE";
        case STATE_WORK_FOCUS:
            return "WORK";
        case STATE_POSTURE_WARNING:
            return "POSTURE!";
        case STATE_BREAK_TIME:
            return "BREAK";
        case STATE_LOW_POWER_SLEEP:
            return "SLEEP";
        default:
            return "UNKNOWN";
    }
}

const char *telemetry_state_name(SystemState_t state) {
    switch (state) {
        case STATE_IDLE:
            return "IDLE";
        case STATE_WORK_FOCUS:
            return "WORK_FOCUS";
        case STATE_POSTURE_WARNING:
            return "POSTURE_WARNING";
        case STATE_BREAK_TIME:
            return "BREAK_TIME";
        case STATE_LOW_POWER_SLEEP:
            return "LOW_POWER_SLEEP";
        default:
            return "UNKNOWN";
    }
}

int telemetry_format_uart_status(char *buf,
                                 size_t buf_size,
                                 uint32_t tick_ms,
                                 SystemState_t state,
                                 uint16_t dist_cm,
                                 uint16_t lux_adc,
                                 uint8_t pwm_pct,
                                 uint32_t timer_sec) {
    if (buf == NULL || buf_size == 0U) {
        return -1;
    }

    return snprintf(buf,
                    buf_size,
                    "TICK=%lu,STATE=%s,DIST=%u,LUX_ADC=%u,PWM=%u,TMR=%lu",
                    (unsigned long)tick_ms,
                    telemetry_state_name(state),
                    (unsigned int)dist_cm,
                    (unsigned int)lux_adc,
                    (unsigned int)pwm_pct,
                    (unsigned long)timer_sec);
}

int telemetry_format_lcd(char *line1,
                         char *line2,
                         size_t line_size,
                         SystemState_t state,
                         uint32_t timer_sec,
                         uint16_t dist_cm,
                         uint8_t pwm_pct) {
    if (line1 == NULL || line2 == NULL || line_size < (LCD_COLS + 1U)) {
        return -1;
    }

    if (state == STATE_LOW_POWER_SLEEP) {
        snprintf(line1, line_size, "%-16s", "SLEEP MODE");
        snprintf(line2, line_size, "%-16s", "");
        return 0;
    }

    uint32_t mins_raw = timer_sec / 60U;
    unsigned int mins = (mins_raw > 99U) ? 99U : (unsigned int)mins_raw;
    unsigned int secs = (unsigned int)(timer_sec % 60U);
    unsigned int dist = (dist_cm > 999U) ? 999U : (unsigned int)dist_cm;
    unsigned int pwm = (pwm_pct > 100U) ? 100U : (unsigned int)pwm_pct;

    snprintf(line1, line_size, "%-8s %02u:%02u  ", lcd_state_tag(state), mins, secs);
    snprintf(line2, line_size, "D:%03ucm L:%03u%%  ", dist, pwm);
    return 0;
}
