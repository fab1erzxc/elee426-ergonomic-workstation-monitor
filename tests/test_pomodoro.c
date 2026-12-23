#include "test_runner.h"
#include "config.h"
#include "types.h"
#include "fsm.h"
#include "telemetry.h"

static int test_button_debounces_glitches_and_classifies_short_vs_long_hold(void) {
    ButtonDebouncer_t btn;
    button_init(&btn);

    /* Short < 50 ms contact bounce/glitch must not trigger any press */
    button_isr_edge(&btn, true, 100U);
    button_isr_edge(&btn, false, 130U);
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 200U));

    /* Bouncy short press: bounces for 15 ms, settles at 315, released at 430 (< 1500 ms) */
    button_isr_edge(&btn, true, 300U);
    button_isr_edge(&btn, false, 305U);
    button_isr_edge(&btn, true, 315U);
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 350U)); /* only 35 ms since 315 */
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 400U)); /* held, not released yet */
    button_isr_edge(&btn, false, 430U);
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 460U)); /* release debouncing */
    ASSERT_EQ_INT(BTN_EVENT_SHORT_PRESS, button_poll(&btn, 480U));
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 600U));

    /* Fast tap completing completely between two 200 ms control polls */
    button_isr_edge(&btn, true, 1020U);
    button_isr_edge(&btn, false, 1110U);
    ASSERT_EQ_INT(BTN_EVENT_SHORT_PRESS, button_poll(&btn, 1200U));

    /* Long hold (>= 1500 ms) fires immediately at threshold without waiting for release */
    button_isr_edge(&btn, true, 2000U);
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 3400U));
    ASSERT_EQ_INT(BTN_EVENT_LONG_HOLD, button_poll(&btn, 3500U));
    /* Subsequent hold polls and final release must not re-fire long or short */
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 3700U));
    button_isr_edge(&btn, false, 3800U);
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 4000U));

    /* Release at 1480 ms (< 1500 ms) polled inside 50 ms release debounce must not misfire LONG_HOLD */
    button_isr_edge(&btn, true, 5000U);
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 5100U));
    button_isr_edge(&btn, false, 6480U);
    ASSERT_EQ_INT(BTN_EVENT_NONE, button_poll(&btn, 6510U));
    ASSERT_EQ_INT(BTN_EVENT_SHORT_PRESS, button_poll(&btn, 6530U));

    return 0;
}

static SensorData_t make_good_sample(uint32_t now_ms) {
    SensorData_t s;
    s.distance_cm = 70U;
    s.distance_valid = true;
    s.lux_adc = 0U;
    s.timestamp_ms = now_ms;
    return s;
}

static int test_fsm_short_press_toggles_idle_work_and_long_hold_resets_with_beep(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);

    /* Short press starts WORK_FOCUS */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 1000U);
    s = make_good_sample(1000U);
    fsm_step(&ctx, &s, 1000U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);

    /* Counts down 3 seconds in 200 ms steps */
    for (uint32_t t = 1200U; t <= 4000U; t += 200U) {
        s = make_good_sample(t);
        fsm_step(&ctx, &s, t);
    }
    ASSERT_EQ_INT(22, ctx.timer_remaining_sec);

    /* Short press pauses to IDLE while preserving 22 seconds */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 4200U);
    s = make_good_sample(4200U);
    fsm_step(&ctx, &s, 4200U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(22, ctx.timer_remaining_sec);

    /* Time passing in IDLE does not decrement timer */
    s = make_good_sample(7200U);
    fsm_step(&ctx, &s, 7200U);
    ASSERT_EQ_INT(22, ctx.timer_remaining_sec);

    /* Short press resumes WORK_FOCUS from 22 seconds */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 7400U);
    s = make_good_sample(7400U);
    fsm_step(&ctx, &s, 7400U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    s = make_good_sample(8400U);
    fsm_step(&ctx, &s, 8400U);
    ASSERT_EQ_INT(21, ctx.timer_remaining_sec);

    /* Long hold resets immediately to IDLE with full duration and confirmation beep */
    fsm_handle_button(&ctx, BTN_EVENT_LONG_HOLD, 8600U);
    s = make_good_sample(8600U);
    fsm_step(&ctx, &s, 8600U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    s = make_good_sample(9000U);
    fsm_step(&ctx, &s, 9000U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    return 0;
}

static SensorData_t make_too_close_sample(uint32_t now_ms) {
    SensorData_t s;
    s.distance_cm = 30U;
    s.distance_valid = true;
    s.lux_adc = 0U;
    s.timestamp_ms = now_ms;
    return s;
}

static int test_fsm_work_countdown_continues_through_posture_warning(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_good_sample(0U);
    fsm_step(&ctx, &s, 0U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);

    /* Lean too close from t=200 for 3 s -> enters POSTURE_WARNING at t=3200 while timer counts 25 -> 22 */
    for (uint32_t t = 200U; t <= 3200U; t += 200U) {
        s = make_too_close_sample(t);
        fsm_step(&ctx, &s, t);
    }
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.prev_state);
    ASSERT_EQ_INT(22, ctx.timer_remaining_sec);

    /* Stay too close for 4 more seconds -> timer continues counting 22 -> 18 */
    for (uint32_t t = 3400U; t <= 7200U; t += 200U) {
        s = make_too_close_sample(t);
        fsm_step(&ctx, &s, t);
    }
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_EQ_INT(18, ctx.timer_remaining_sec);

    /* Sit back to 70 cm -> restores WORK_FOCUS seamlessly at 18 s */
    s = make_good_sample(7400U);
    fsm_step(&ctx, &s, 7400U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    ASSERT_EQ_INT(18, ctx.timer_remaining_sec);

    s = make_good_sample(8000U);
    fsm_step(&ctx, &s, 8000U);
    ASSERT_EQ_INT(17, ctx.timer_remaining_sec);

    /* Short press during POSTURE_WARNING pauses prev_state, long hold resets to IDLE with beep */
    for (uint32_t t = 8200U; t <= 11200U; t += 200U) {
        s = make_too_close_sample(t);
        fsm_step(&ctx, &s, t);
    }
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 11400U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.prev_state);
    fsm_handle_button(&ctx, BTN_EVENT_LONG_HOLD, 11600U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.buzzer_active);
    return 0;
}

static int test_fsm_work_completion_cycles_through_1hz_blink_break_back_to_idle(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_good_sample(0U);
    fsm_step(&ctx, &s, 0U);

    /* Advance full 25 s work interval in 200 ms steps */
    for (uint32_t t = 200U; t <= 24800U; t += 200U) {
        s = make_good_sample(t);
        fsm_step(&ctx, &s, t);
        ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    }
    ASSERT_EQ_INT(1, ctx.timer_remaining_sec);

    /* At t=25000 work reaches 0 -> audio chime + BREAK_TIME (5 s in demo) */
    s = make_good_sample(25000U);
    fsm_step(&ctx, &s, 25000U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    ASSERT_EQ_INT(5, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.buzzer_active);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.red_led);

    /* Chime turns off after 400 ms; green LED blinks at 1 Hz (ON 0..499 ms, OFF 500..999 ms) */
    s = make_good_sample(25400U);
    fsm_step(&ctx, &s, 25400U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    ASSERT_TRUE(ctx.outputs.green_led);

    s = make_good_sample(25600U);
    fsm_step(&ctx, &s, 25600U);
    ASSERT_FALSE(ctx.outputs.green_led);

    s = make_good_sample(26000U);
    fsm_step(&ctx, &s, 26000U);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_EQ_INT(4, ctx.timer_remaining_sec);

    /* Advance remaining break seconds -> at t=30000 transitions to IDLE with chime & 25 s reload */
    for (uint32_t t = 26200U; t <= 29800U; t += 200U) {
        s = make_good_sample(t);
        fsm_step(&ctx, &s, t);
        ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    }

    s = make_good_sample(30000U);
    fsm_step(&ctx, &s, 30000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.buzzer_active);
    ASSERT_TRUE(ctx.outputs.green_led);

    s = make_good_sample(30400U);
    fsm_step(&ctx, &s, 30400U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* Short press in BREAK_TIME is ignored; long hold resets immediately to IDLE with beep */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 31000U);
    s = make_good_sample(31000U);
    fsm_step(&ctx, &s, 31000U);
    for (uint32_t t = 31200U; t <= 56000U; t += 200U) {
        s = make_good_sample(t);
        fsm_step(&ctx, &s, t);
    }
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 56200U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    fsm_handle_button(&ctx, BTN_EVENT_LONG_HOLD, 56400U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.buzzer_active);
    return 0;
}

static int test_fsm_runtime_demo_mode_switch_updates_timings_and_durations(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Start in DEMO mode (25 s work, 3 s grace) */
    fsm_init(&ctx, true);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);

    /* Switch to NORMAL in IDLE -> reloads 25 min (1500 s) and 10 s posture grace */
    fsm_set_demo_mode(&ctx, false);
    ASSERT_FALSE(ctx.demo_mode);
    ASSERT_EQ_INT(1500, ctx.timer_remaining_sec);

    s = make_too_close_sample(0U);
    fsm_step(&ctx, &s, 0U);
    s = make_too_close_sample(4000U);
    fsm_step(&ctx, &s, 4000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state); /* 4 s < 10 s normal grace */

    /* Switch back to DEMO while in IDLE -> reloads 25 s and triggers posture warning at 3 s */
    fsm_set_demo_mode(&ctx, true);
    ASSERT_TRUE(ctx.demo_mode);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);

    /* Switch NORMAL while WORK_FOCUS is active, then back to DEMO clamps >25 s */
    fsm_set_demo_mode(&ctx, false);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 5000U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    ASSERT_EQ_INT(1500, ctx.timer_remaining_sec);

    fsm_set_demo_mode(&ctx, true);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);

    /* Paused remaining seconds in IDLE are preserved when DEMO -> NORMAL, clamped when NORMAL -> DEMO */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 10000U); /* pause at 20 s after 5 s */
    ctx.timer_remaining_sec = 20U;
    fsm_set_demo_mode(&ctx, false);
    ASSERT_EQ_INT(20, ctx.timer_remaining_sec);

    ctx.state = STATE_LOW_POWER_SLEEP;
    ctx.timer_remaining_sec = 600U;
    fsm_set_demo_mode(&ctx, true);
    ASSERT_EQ_INT(25, ctx.timer_remaining_sec);
    return 0;
}

static UartCommand_t feed_uart_bytes(UartCmdParser_t *parser, const char *bytes, size_t len) {
    UartCommand_t last = UART_CMD_NONE;
    for (size_t i = 0U; i < len; i++) {
        UartCommand_t cmd = telemetry_uart_cmd_feed_char(parser, bytes[i]);
        if (cmd != UART_CMD_NONE) {
            last = cmd;
        }
    }
    return last;
}

static UartCommand_t feed_uart_str(UartCmdParser_t *parser, const char *s) {
    UartCommand_t last = UART_CMD_NONE;
    for (size_t i = 0U; s[i] != '\0'; i++) {
        UartCommand_t cmd = telemetry_uart_cmd_feed_char(parser, s[i]);
        if (cmd != UART_CMD_NONE) {
            last = cmd;
        }
    }
    return last;
}

static int test_telemetry_uart_parser_handles_demo_normal_toggle_and_noise(void) {
    UartCmdParser_t parser;
    telemetry_uart_cmd_init(&parser);

    ASSERT_EQ_INT(UART_CMD_NORMAL, feed_uart_str(&parser, "NORMAL\n"));
    ASSERT_EQ_INT(UART_CMD_DEMO, feed_uart_str(&parser, "  demo \r\n"));
    ASSERT_EQ_INT(UART_CMD_TOGGLE, feed_uart_str(&parser, "Toggle\r"));
    ASSERT_EQ_INT(UART_CMD_NONE, feed_uart_str(&parser, "UNKNOWN\n"));
    /* Oversized garbage line must be ignored and not leak into the next valid command */
    ASSERT_EQ_INT(UART_CMD_NONE, feed_uart_str(&parser, "THIS_IS_WAY_TOO_LONG_COMMAND\n"));
    ASSERT_EQ_INT(UART_CMD_NORMAL, feed_uart_str(&parser, "normal\n"));

    /* Embedded NUL must reject the line without leaking into the next valid command */
    static const char embedded_nul[] = "DEMO\0GARBAGE\n";
    ASSERT_EQ_INT(UART_CMD_NONE,
                  feed_uart_bytes(&parser, embedded_nul, sizeof(embedded_nul) - 1U));
    ASSERT_EQ_INT(UART_CMD_NORMAL, feed_uart_str(&parser, "NORMAL\n"));

    /* Non-printable control byte inside a command must be rejected */
    ASSERT_EQ_INT(UART_CMD_NONE, feed_uart_str(&parser, "DE\x01MO\n"));
    ASSERT_EQ_INT(UART_CMD_TOGGLE, feed_uart_str(&parser, "TOGGLE\n"));

    /* Trailing tab whitespace must still parse cleanly */
    ASSERT_EQ_INT(UART_CMD_DEMO, feed_uart_str(&parser, "DEMO\t\n"));
    return 0;
}

static void sim_uart_tx_byte(SwUartRx_t *rx, uint8_t byte, uint32_t *t_us) {
    /* Start bit (0) */
    sw_uart_rx_isr_edge(rx, false, *t_us);
    bool prev = false;
    *t_us += SW_UART_BIT_US;
    for (uint8_t b = 0U; b < 8U; b++) {
        bool bit = (((byte >> b) & 1U) != 0U);
        if (bit != prev) {
            sw_uart_rx_isr_edge(rx, bit, *t_us);
            prev = bit;
        }
        *t_us += SW_UART_BIT_US;
    }
    /* Stop bit (1) */
    if (!prev) {
        sw_uart_rx_isr_edge(rx, true, *t_us);
    }
    *t_us += SW_UART_BIT_US;
}

static int test_sw_uart_rx_decodes_9600_edges_and_trailing_high_bit(void) {
    SwUartRx_t rx;
    UartCmdParser_t parser;
    sw_uart_rx_init(&rx);
    telemetry_uart_cmd_init(&parser);

    /* Exact Wokwi PA10 intervals for 'N','O' + full "NORMAL\n" stream */
    uint32_t t_us = 10000U;
    const char *msg = "NORMAL\n";
    for (size_t i = 0U; msg[i] != '\0'; i++) {
        sim_uart_tx_byte(&rx, (uint8_t)msg[i], &t_us);
    }
    sw_uart_rx_flush(&rx, t_us + 500U);

    UartCommand_t got = UART_CMD_NONE;
    int ch;
    while ((ch = sw_uart_rx_pop(&rx)) >= 0) {
        UartCommand_t cmd = telemetry_uart_cmd_feed_char(&parser, (char)ch);
        if (cmd != UART_CMD_NONE) {
            got = cmd;
        }
    }
    ASSERT_EQ_INT(UART_CMD_NORMAL, got);

    /* Trailing MSB=1 byte (0x81) stays HIGH into stop bit and must flush cleanly */
    t_us += 2000U;
    sim_uart_tx_byte(&rx, 0x81U, &t_us);
    sw_uart_rx_flush(&rx, t_us + 200U);
    ASSERT_EQ_INT(0x81, sw_uart_rx_pop(&rx));
    ASSERT_EQ_INT(-1, sw_uart_rx_pop(&rx));
    return 0;
}

static int test_sw_uart_rx_rejects_midframe_glitch_and_handles_extreme_timeout(void) {
    SwUartRx_t rx;
    sw_uart_rx_init(&rx);

    /* Short mid-frame glitch (dt < SW_UART_BIT_US / 2U) must abort frame without pushing garbage */
    uint32_t t = 10000U;
    sw_uart_rx_isr_edge(&rx, false, t);                  /* start bit */
    sw_uart_rx_isr_edge(&rx, true, t + SW_UART_BIT_US);  /* bit 0 = 0, transition to high */
    sw_uart_rx_isr_edge(&rx, false, t + (2U * SW_UART_BIT_US)); /* bit 1 = 1, transition to low */
    sw_uart_rx_isr_edge(&rx, true, t + (2U * SW_UART_BIT_US) + 12U); /* glitch: dt=12 < 52 */
    sw_uart_rx_flush(&rx, t + (2U * SW_UART_BIT_US) + 2000U);
    ASSERT_EQ_INT(-1, sw_uart_rx_pop(&rx));

    /* Extreme timeout on stuck-low frame (dt = 0xFFFFFFF0U) must abort without pushing garbage */
    sw_uart_rx_init(&rx);
    uint32_t start = 10000U;
    sw_uart_rx_isr_edge(&rx, false, start);
    sw_uart_rx_isr_edge(&rx, true, start + 0xFFFFFFF0U);
    ASSERT_EQ_INT(-1, sw_uart_rx_pop(&rx));

    sw_uart_rx_init(&rx);
    sw_uart_rx_isr_edge(&rx, false, start);
    sw_uart_rx_flush(&rx, start + 0xFFFFFFF0U);
    ASSERT_EQ_INT(-1, sw_uart_rx_pop(&rx));

    /* Extreme timeout on trailing-high valid frame (0x81) must not wrap nbits to 0 */
    sw_uart_rx_init(&rx);
    uint32_t t_hi = start;
    sim_uart_tx_byte(&rx, 0x81U, &t_hi);
    sw_uart_rx_flush(&rx, start + (8U * SW_UART_BIT_US) + 0xFFFFFFF0U);
    ASSERT_EQ_INT(0x81, sw_uart_rx_pop(&rx));
    ASSERT_EQ_INT(-1, sw_uart_rx_pop(&rx));
    return 0;
}

static int test_telemetry_format_uart_status_rejects_truncation(void) {
    SystemContext_t ctx;
    SensorData_t s = make_good_sample(1000U);
    fsm_init(&ctx, true);

    char small_buf[16];
    ASSERT_EQ_INT(-1, telemetry_format_uart_status(small_buf, sizeof(small_buf), 1000U, &ctx, &s));

    char full_buf[128];
    int len = telemetry_format_uart_status(full_buf, sizeof(full_buf), 1000U, &ctx, &s);
    ASSERT_TRUE(len > 0);
    ASSERT_TRUE((size_t)len < sizeof(full_buf));
    return 0;
}

int main(void) {
    printf("Running pomodoro & EXTI host tests:\n");
    RUN_TEST(test_button_debounces_glitches_and_classifies_short_vs_long_hold);
    RUN_TEST(test_fsm_short_press_toggles_idle_work_and_long_hold_resets_with_beep);
    RUN_TEST(test_fsm_work_countdown_continues_through_posture_warning);
    RUN_TEST(test_fsm_work_completion_cycles_through_1hz_blink_break_back_to_idle);
    RUN_TEST(test_fsm_runtime_demo_mode_switch_updates_timings_and_durations);
    RUN_TEST(test_telemetry_uart_parser_handles_demo_normal_toggle_and_noise);
    RUN_TEST(test_sw_uart_rx_decodes_9600_edges_and_trailing_high_bit);
    RUN_TEST(test_sw_uart_rx_rejects_midframe_glitch_and_handles_extreme_timeout);
    RUN_TEST(test_telemetry_format_uart_status_rejects_truncation);
    TEST_SUMMARY();
}
