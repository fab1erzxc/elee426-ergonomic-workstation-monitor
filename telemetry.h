#ifndef TELEMETRY_H
#define TELEMETRY_H

#include "config.h"
#include "types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UART_CMD_BUF_SIZE 16U
#define SW_UART_RX_BUF_SIZE 64U
#define SW_UART_BIT_US 104U

typedef struct {
    bool in_frame;
    uint8_t bit_pos;
    uint8_t rx_byte;
    uint8_t last_level;
    uint32_t last_edge_us;
    uint8_t head;
    uint8_t tail;
    char buf[SW_UART_RX_BUF_SIZE];
} SwUartRx_t;

/**
 * Initialize software 9600-baud EXTI+microsecond UART RX decoder.
 */
void sw_uart_rx_init(SwUartRx_t *rx);

/**
 * Feed a pin-change edge (pin_high, timestamp now_us) from EXTI ISR.
 */
void sw_uart_rx_isr_edge(SwUartRx_t *rx, bool pin_high, uint32_t now_us);

/**
 * Finalize a trailing high stop-bit byte after idle time when no further edge arrives.
 */
void sw_uart_rx_flush(SwUartRx_t *rx, uint32_t now_us);

/**
 * Pop one decoded byte, or return -1 when empty.
 */
int sw_uart_rx_pop(SwUartRx_t *rx);

typedef enum {
    UART_CMD_NONE = 0,
    UART_CMD_DEMO,
    UART_CMD_NORMAL,
    UART_CMD_TOGGLE
} UartCommand_t;

typedef struct {
    char buf[UART_CMD_BUF_SIZE];
    size_t len;
    bool overflow;
} UartCmdParser_t;

/**
 * Initialize a non-blocking UART command line parser.
 */
void telemetry_uart_cmd_init(UartCmdParser_t *parser);

/**
 * Feed one received UART byte; returns a parsed command on newline, else UART_CMD_NONE.
 */
UartCommand_t telemetry_uart_cmd_feed_char(UartCmdParser_t *parser, char ch);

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
 * Format an FSM transition event line on state change:
 *   [EVT] FSM: <FROM> -> <TO> (<CAUSE>)
 * Returns length written (> 0) on a state change, 0 when cause == FSM_CAUSE_NONE
 * or from_state == to_state (suppresses X -> X lines), or -1 on invalid args.
 */
int telemetry_format_fsm_event(char *buf,
                               size_t buf_size,
                               const FsmEvent_t *event);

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
 * Format a runtime profile switch telemetry event:
 *   [EVT] MODE=<DEMO|NORMAL>,TMR=<sec>
 * Returns number of characters written (excluding NUL), or -1 on invalid args.
 */
int telemetry_format_mode_event(char *buf,
                                size_t buf_size,
                                const Pomodoro_t *pomodoro);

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
