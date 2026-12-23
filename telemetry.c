#include "telemetry.h"
#include "config.h"
#include <stdio.h>
#include <string.h>

static void sw_uart_push_byte(SwUartRx_t *rx, uint8_t byte) {
    uint8_t next_head = (uint8_t)((rx->head + 1U) % SW_UART_RX_BUF_SIZE);
    if (next_head != rx->tail) {
        rx->buf[rx->head] = (char)byte;
        rx->head = next_head;
    }
}

static void sw_uart_advance_bits(SwUartRx_t *rx, uint32_t nbits, uint8_t level) {
    for (uint32_t k = 0U; k < nbits && rx->bit_pos < 10U; k++) {
        if (rx->bit_pos >= 1U && rx->bit_pos <= 8U && level != 0U) {
            rx->rx_byte |= (uint8_t)(1U << (rx->bit_pos - 1U));
        }
        rx->bit_pos++;
    }
}

void sw_uart_rx_init(SwUartRx_t *rx) {
    if (rx == NULL) {
        return;
    }

    rx->in_frame = false;
    rx->bit_pos = 0U;
    rx->rx_byte = 0U;
    rx->last_level = 1U;
    rx->last_edge_us = 0U;
    rx->head = 0U;
    rx->tail = 0U;
}

void sw_uart_rx_isr_edge(SwUartRx_t *rx, bool pin_high, uint32_t now_us) {
    if (rx == NULL) {
        return;
    }

    uint8_t new_level = pin_high ? 1U : 0U;
    if (rx->in_frame) {
        uint32_t dt = (uint32_t)(now_us - rx->last_edge_us);

        if (dt > (12U * SW_UART_BIT_US)) {
            if (rx->last_level == 1U && rx->bit_pos < 9U) {
                sw_uart_advance_bits(rx, (uint32_t)(9U - rx->bit_pos), 1U);
                sw_uart_push_byte(rx, rx->rx_byte);
            }
            rx->in_frame = false;
        } else {
            uint32_t nbits = (dt + (SW_UART_BIT_US / 2U)) / SW_UART_BIT_US;
            if (nbits == 0U) {
                rx->in_frame = false;
            } else {
                sw_uart_advance_bits(rx, nbits, rx->last_level);
                if (rx->bit_pos >= 9U) {
                    bool valid_stop = (rx->last_level == 1U) || (new_level == 1U);
                    if (valid_stop) {
                        sw_uart_push_byte(rx, rx->rx_byte);
                    }
                    rx->in_frame = false;
                } else {
                    rx->last_level = new_level;
                    rx->last_edge_us = now_us;
                }
            }
        }
    }

    if (!rx->in_frame && new_level == 0U) {
        rx->in_frame = true;
        rx->bit_pos = 0U;
        rx->rx_byte = 0U;
        rx->last_level = 0U;
        rx->last_edge_us = now_us;
    }
}

void sw_uart_rx_flush(SwUartRx_t *rx, uint32_t now_us) {
    if (rx == NULL || !rx->in_frame) {
        return;
    }

    uint32_t dt = (uint32_t)(now_us - rx->last_edge_us);
    if (dt > (12U * SW_UART_BIT_US)) {
        if (rx->last_level == 1U && rx->bit_pos < 9U) {
            sw_uart_advance_bits(rx, (uint32_t)(9U - rx->bit_pos), 1U);
            sw_uart_push_byte(rx, rx->rx_byte);
        }
        rx->in_frame = false;
        return;
    }

    uint32_t nbits = (dt + (SW_UART_BIT_US / 2U)) / SW_UART_BIT_US;
    if (rx->last_level == 1U && rx->bit_pos < 9U && (rx->bit_pos + nbits) >= 9U) {
        sw_uart_advance_bits(rx, (uint32_t)(9U - rx->bit_pos), 1U);
        sw_uart_push_byte(rx, rx->rx_byte);
        rx->in_frame = false;
    }
}

int sw_uart_rx_pop(SwUartRx_t *rx) {
    if (rx == NULL || rx->head == rx->tail) {
        return -1;
    }

    uint8_t ch = (uint8_t)rx->buf[rx->tail];
    rx->tail = (uint8_t)((rx->tail + 1U) % SW_UART_RX_BUF_SIZE);
    return (int)ch;
}

static char ascii_upper(char ch) {
    if (ch >= 'a' && ch <= 'z') {
        return (char)(ch - ('a' - 'A'));
    }
    return ch;
}

static bool is_uart_space(char ch) {
    return (ch == ' ' || ch == '\t');
}

void telemetry_uart_cmd_init(UartCmdParser_t *parser) {
    if (parser == NULL) {
        return;
    }

    parser->len = 0U;
    parser->overflow = false;
    parser->buf[0] = '\0';
}

UartCommand_t telemetry_uart_cmd_feed_char(UartCmdParser_t *parser, char ch) {
    static const struct {
        const char *token;
        UartCommand_t cmd;
    } CMD_MAP[] = {
        { "DEMO",   UART_CMD_DEMO   },
        { "NORMAL", UART_CMD_NORMAL },
        { "TOGGLE", UART_CMD_TOGGLE }
    };

    if (parser == NULL) {
        return UART_CMD_NONE;
    }

    if (ch == '\r' || ch == '\n') {
        bool overflow = parser->overflow;
        size_t len = parser->len;
        parser->len = 0U;
        parser->overflow = false;

        if (overflow || len == 0U) {
            return UART_CMD_NONE;
        }
        while (len > 0U && is_uart_space(parser->buf[len - 1U])) {
            len--;
        }
        parser->buf[len] = '\0';

        for (size_t i = 0U; i < (sizeof(CMD_MAP) / sizeof(CMD_MAP[0])); i++) {
            if (strcmp(parser->buf, CMD_MAP[i].token) == 0) {
                return CMD_MAP[i].cmd;
            }
        }
        return UART_CMD_NONE;
    }

    if (parser->len == 0U && is_uart_space(ch)) {
        return UART_CMD_NONE;
    }

    if (!is_uart_space(ch) && ((unsigned char)ch < 0x20U || (unsigned char)ch > 0x7EU)) {
        parser->overflow = true;
        return UART_CMD_NONE;
    }

    if (!parser->overflow) {
        if (parser->len < (UART_CMD_BUF_SIZE - 1U)) {
            parser->buf[parser->len++] = ascii_upper(ch);
        } else {
            parser->overflow = true;
        }
    }

    return UART_CMD_NONE;
}

typedef struct {
    const char *uart_name;
    const char *lcd_tag;
} StateLabel_t;

static const StateLabel_t STATE_LABELS[] = {
    [STATE_IDLE]            = { "IDLE",            "IDLE"     },
    [STATE_WORK_FOCUS]      = { "WORK_FOCUS",      "WORK"     },
    [STATE_POSTURE_WARNING] = { "POSTURE_WARNING", "POSTURE!" },
    [STATE_BREAK_TIME]      = { "BREAK_TIME",      "BREAK"    },
    [STATE_LOW_POWER_SLEEP] = { "LOW_POWER_SLEEP", "SLEEP MODE" }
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

static const char * const CAUSE_NAMES[] = {
    [FSM_CAUSE_NONE]                  = "NONE",
    [FSM_CAUSE_SHORT_PRESS_START]     = "SHORT_PRESS_START",
    [FSM_CAUSE_SHORT_PRESS_PAUSE]     = "SHORT_PRESS_PAUSE",
    [FSM_CAUSE_LONG_HOLD_RESET]       = "LONG_HOLD_RESET",
    [FSM_CAUSE_POSTURE_GRACE_EXPIRED] = "POSTURE_GRACE_EXPIRED",
    [FSM_CAUSE_POSTURE_RECOVERED]     = "POSTURE_RECOVERED",
    [FSM_CAUSE_WORK_COMPLETED]        = "WORK_COMPLETED",
    [FSM_CAUSE_BREAK_COMPLETED]       = "BREAK_COMPLETED",
    [FSM_CAUSE_AWAY_TIMEOUT]          = "AWAY_TIMEOUT",
    [FSM_CAUSE_PROXIMITY_WAKE]        = "PROXIMITY_WAKE",
    [FSM_CAUSE_BUTTON_WAKE]           = "BUTTON_WAKE"
};

static const char *telemetry_cause_name(FsmCause_t cause) {
    size_t idx = (size_t)cause;
    if (idx >= (sizeof(CAUSE_NAMES) / sizeof(CAUSE_NAMES[0]))) {
        return "UNKNOWN";
    }
    return CAUSE_NAMES[idx];
}

int telemetry_format_fsm_event(char *buf,
                               size_t buf_size,
                               const FsmEvent_t *event) {
    if (buf == NULL || buf_size == 0U || event == NULL) {
        return -1;
    }

    if (event->cause == FSM_CAUSE_NONE || event->from_state == event->to_state) {
        buf[0] = '\0';
        return 0;
    }

    int ret = snprintf(buf,
                       buf_size,
                       "[EVT] FSM: %s -> %s (%s)",
                       telemetry_state_name(event->from_state),
                       telemetry_state_name(event->to_state),
                       telemetry_cause_name(event->cause));
    if (ret < 0 || (size_t)ret >= buf_size) {
        return -1;
    }
    return ret;
}

int telemetry_format_uart_status(char *buf,
                                 size_t buf_size,
                                 uint32_t tick_ms,
                                 const SystemContext_t *ctx,
                                 const SensorData_t *sensors) {
    if (buf == NULL || buf_size == 0U || ctx == NULL || sensors == NULL) {
        return -1;
    }

    uint32_t remaining = pomodoro_remaining_sec(&ctx->pomodoro);
    int ret = snprintf(buf,
                       buf_size,
                       "TICK=%lu,STATE=%s,DIST=%u,LUX_ADC=%u,PWM=%u,TMR=%lu",
                       (unsigned long)tick_ms,
                       telemetry_state_name(ctx->state),
                       (unsigned int)sensors->distance_cm,
                       (unsigned int)sensors->lux_adc,
                       (unsigned int)ctx->outputs.lamp_pwm_pct,
                       (unsigned long)remaining);
    if (ret < 0 || (size_t)ret >= buf_size) {
        return -1;
    }
    return ret;
}

int telemetry_format_mode_event(char *buf,
                                size_t buf_size,
                                const Pomodoro_t *pomodoro) {
    if (buf == NULL || buf_size == 0U || pomodoro == NULL) {
        return -1;
    }

    int ret = snprintf(buf,
                       buf_size,
                       "[EVT] MODE=%s,TMR=%lu",
                       pomodoro_is_demo_mode(pomodoro) ? "DEMO" : "NORMAL",
                       (unsigned long)pomodoro_remaining_sec(pomodoro));
    if (ret < 0 || (size_t)ret >= buf_size) {
        return -1;
    }
    return ret;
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

    uint32_t remaining = pomodoro_remaining_sec(&ctx->pomodoro);
    uint32_t mins_raw = remaining / 60U;
    unsigned int mins = (mins_raw > 99U) ? 99U : (unsigned int)mins_raw;
    unsigned int secs = (unsigned int)(remaining % 60U);
    unsigned int dist = (sensors->distance_cm > 999U) ? 999U : (unsigned int)sensors->distance_cm;
    unsigned int pwm = (ctx->outputs.lamp_pwm_pct > 100U) ? 100U : (unsigned int)ctx->outputs.lamp_pwm_pct;

    const char *tag = lookup_state_label(ctx->state)->lcd_tag;
    if (strlen(tag) > 8U) {
        snprintf(line1, line_size, "%-10s %02u:%02u", tag, mins, secs);
    } else {
        snprintf(line1, line_size, "%-8s %02u:%02u  ", tag, mins, secs);
    }
    snprintf(line2, line_size, "D:%03ucm L:%03u%%  ", dist, pwm);
    return 0;
}
