#include "test_runner.h"
#include "config.h"
#include "types.h"
#include "sensors.h"
#include "actuators.h"
#include "fsm.h"
#include "telemetry.h"

static SensorData_t make_sample(uint16_t dist_cm, bool valid, uint16_t lux_adc, uint32_t now_ms) {
    SensorData_t s;
    s.distance_cm = dist_cm;
    s.distance_valid = valid;
    s.lux_adc = lux_adc;
    s.timestamp_ms = now_ms;
    return s;
}

static int test_fsm_away_timeout_transitions_any_awake_state_to_sleep(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Demo mode (8 s): IDLE with active lamp -> >120 cm for 8 s -> LOW_POWER_SLEEP */
    fsm_init(&ctx, true);
    s = make_sample(70U, true, 3950U, 0U);
    fsm_step(&ctx, &s, 0U);
    ASSERT_TRUE(ctx.outputs.lamp_pwm_pct > 0U);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);

    s = make_sample(150U, true, 3950U, 1000U);
    fsm_step(&ctx, &s, 1000U);
    s = make_sample(150U, true, 3950U, 8800U);
    fsm_step(&ctx, &s, 8800U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);

    s = make_sample(150U, true, 3950U, 9000U);
    fsm_step(&ctx, &s, 9000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

    /* Normal mode (30 s): WORK_FOCUS with sustained timeouts -> LOW_POWER_SLEEP preserving timer */
    fsm_init(&ctx, false);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 2000U, 0U);
    fsm_step(&ctx, &s, 0U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);

    s = make_sample(0U, false, 2000U, 1000U);
    fsm_step(&ctx, &s, 1000U);
    s = make_sample(0U, false, 2000U, 30800U);
    fsm_step(&ctx, &s, 30800U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);

    s = make_sample(0U, false, 2000U, 31000U);
    fsm_step(&ctx, &s, 31000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(1469, ctx.timer_remaining_sec);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

    /* Pausing in sleep does not continue decrementing timer */
    s = make_sample(0U, false, 2000U, 36000U);
    fsm_step(&ctx, &s, 36000U);
    ASSERT_EQ_INT(1469, ctx.timer_remaining_sec);

    /* POSTURE_WARNING -> away for 8 s -> LOW_POWER_SLEEP clears red LED and buzzer */
    fsm_init(&ctx, true);
    s = make_sample(30U, true, 1000U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(30U, true, 1000U, 3000U);
    fsm_step(&ctx, &s, 3000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);

    s = make_sample(135U, true, 1000U, 3200U);
    fsm_step(&ctx, &s, 3200U);
    s = make_sample(135U, true, 1000U, 11200U);
    fsm_step(&ctx, &s, 11200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* BREAK_TIME (normal 300 s) -> away for 30 s -> LOW_POWER_SLEEP clears green LED */
    fsm_init(&ctx, false);
    ctx.state = STATE_BREAK_TIME;
    ctx.timer_remaining_sec = 300U;
    ctx.timer_tick_init = true;
    ctx.timer_last_tick_ms = 0U;
    s = make_sample(140U, true, 1000U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(140U, true, 1000U, 30000U);
    fsm_step(&ctx, &s, 30000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(WORK_DURATION_NORMAL_SEC, ctx.timer_remaining_sec);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

    return 0;
}

static int test_fsm_break_to_sleep_resets_timer_to_work_duration(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Normal mode: WORK_FOCUS -> BREAK_TIME -> away 30 s -> LOW_POWER_SLEEP reloads 1500 s */
    fsm_init(&ctx, false);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 1000U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(70U, true, 1000U, 1500000U);
    fsm_step(&ctx, &s, 1500000U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    ASSERT_EQ_INT(BREAK_DURATION_NORMAL_SEC, ctx.timer_remaining_sec);

    s = make_sample(140U, true, 1000U, 1501000U);
    fsm_step(&ctx, &s, 1501000U);
    s = make_sample(140U, true, 1000U, 1531000U);
    fsm_step(&ctx, &s, 1531000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(WORK_DURATION_NORMAL_SEC, ctx.timer_remaining_sec);

    /* Wake into paused IDLE: timer stays at 1500 s without decrementing */
    s = make_sample(110U, true, 1000U, 1540000U);
    fsm_step(&ctx, &s, 1540000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(WORK_DURATION_NORMAL_SEC, ctx.timer_remaining_sec);
    s = make_sample(70U, true, 1000U, 1545000U);
    fsm_step(&ctx, &s, 1545000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(WORK_DURATION_NORMAL_SEC, ctx.timer_remaining_sec);

    /* Demo mode: away starts near end of WORK_FOCUS, expires during BREAK_TIME -> reloads 25 s */
    fsm_init(&ctx, true);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 1000U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(150U, true, 1000U, 21000U);
    fsm_step(&ctx, &s, 21000U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);

    s = make_sample(150U, true, 1000U, 25000U);
    fsm_step(&ctx, &s, 25000U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    ASSERT_EQ_INT(BREAK_DURATION_DEMO_SEC, ctx.timer_remaining_sec);

    s = make_sample(150U, true, 1000U, 29000U);
    fsm_step(&ctx, &s, 29000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(WORK_DURATION_DEMO_SEC, ctx.timer_remaining_sec);

    /* Wake into paused IDLE: timer stays at 25 s without decrementing */
    s = make_sample(70U, true, 1000U, 31000U);
    fsm_step(&ctx, &s, 31000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(WORK_DURATION_DEMO_SEC, ctx.timer_remaining_sec);
    s = make_sample(70U, true, 1000U, 34000U);
    fsm_step(&ctx, &s, 34000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(WORK_DURATION_DEMO_SEC, ctx.timer_remaining_sec);

    return 0;
}

static int test_fsm_away_hysteresis_and_proximity_wakeup_to_paused_idle(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Away for 7 s (< 8 s demo), dip into 115 cm hysteresis -> resets away timer */
    fsm_init(&ctx, true);
    s = make_sample(140U, true, 2000U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(140U, true, 2000U, 7000U);
    fsm_step(&ctx, &s, 7000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);

    s = make_sample(115U, true, 2000U, 7200U);
    fsm_step(&ctx, &s, 7200U);
    ASSERT_FALSE(ctx.away_active);

    s = make_sample(140U, true, 2000U, 7400U);
    fsm_step(&ctx, &s, 7400U);
    s = make_sample(140U, true, 2000U, 15200U);
    fsm_step(&ctx, &s, 15200U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);

    s = make_sample(140U, true, 2000U, 15400U);
    fsm_step(&ctx, &s, 15400U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);

    /* Staying at 115 cm, 111 cm (> 110 cm), or invalid timeout must NOT wake */
    s = make_sample(115U, true, 3950U, 16000U);
    fsm_step(&ctx, &s, 16000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);

    s = make_sample(111U, true, 3950U, 16200U);
    fsm_step(&ctx, &s, 16200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);

    s = make_sample(50U, false, 3950U, 16400U);
    fsm_step(&ctx, &s, 16400U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);

    /* Exact outer normal boundary (110 cm) wakes into paused IDLE */
    s = make_sample(110U, true, 3950U, 16600U);
    fsm_step(&ctx, &s, 16600U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);

    /* Work focus timer pauses in sleep, then wakes into IDLE (< 110 cm) preserving remaining seconds */
    fsm_init(&ctx, true);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 2005U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(70U, true, 2005U, 5000U);
    fsm_step(&ctx, &s, 5000U);
    ASSERT_EQ_INT(20, ctx.timer_remaining_sec);

    s = make_sample(150U, true, 2005U, 5200U);
    fsm_step(&ctx, &s, 5200U);
    s = make_sample(150U, true, 2005U, 13200U);
    fsm_step(&ctx, &s, 13200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(12, ctx.timer_remaining_sec);

    /* Return at 109 cm (< 110 cm) wakes immediately into paused IDLE with adaptive light & backlight */
    s = make_sample(109U, true, 2005U, 20000U);
    fsm_step(&ctx, &s, 20000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(12, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);
    ASSERT_EQ_INT(5, ctx.outputs.lamp_pwm_pct);

    /* Timer stays paused in IDLE until user presses button */
    s = make_sample(80U, true, 2005U, 23000U);
    fsm_step(&ctx, &s, 23000U);
    ASSERT_EQ_INT(12, ctx.timer_remaining_sec);

    return 0;
}

static int test_fsm_button_wakes_sleep_into_paused_idle_and_resumes(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Start WORK_FOCUS, advance 6 s -> 19 s left, go away 8 s -> sleep with 11 s left */
    fsm_init(&ctx, true);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 2005U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(70U, true, 2005U, 6000U);
    fsm_step(&ctx, &s, 6000U);
    ASSERT_EQ_INT(19, ctx.timer_remaining_sec);

    s = make_sample(150U, true, 2005U, 6200U);
    fsm_step(&ctx, &s, 6200U);
    s = make_sample(150U, true, 2005U, 14200U);
    fsm_step(&ctx, &s, 14200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(11, ctx.timer_remaining_sec);

    /* Short button press wakes into paused IDLE preserving 11 s (does NOT auto-start work) */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 20000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(11, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);

    /* Even if sensor sample is still > 120 cm on that tick, it starts a fresh away window instead of re-sleeping */
    s = make_sample(150U, true, 2005U, 20000U);
    fsm_step(&ctx, &s, 20000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(5, ctx.outputs.lamp_pwm_pct);

    /* Second short press resumes WORK_FOCUS from 11 s */
    s = make_sample(70U, true, 2005U, 20200U);
    fsm_step(&ctx, &s, 20200U);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 20400U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    s = make_sample(70U, true, 2005U, 21400U);
    fsm_step(&ctx, &s, 21400U);
    ASSERT_EQ_INT(10, ctx.timer_remaining_sec);

    /* Long hold in sleep also wakes into paused IDLE preserving remaining seconds */
    ctx.state = STATE_LOW_POWER_SLEEP;
    ctx.outputs.lcd_backlight = false;
    fsm_handle_button(&ctx, BTN_EVENT_LONG_HOLD, 30000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(10, ctx.timer_remaining_sec);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    return 0;
}

static int test_telemetry_formats_sleep_mode_lcd_and_uart(void) {
    SystemContext_t ctx;
    SensorData_t s;
    char line1[17];
    char line2[17];
    char uart[128];

    fsm_init(&ctx, true);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 2005U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(150U, true, 2005U, 2000U);
    fsm_step(&ctx, &s, 2000U);
    s = make_sample(150U, true, 2005U, 10000U);
    fsm_step(&ctx, &s, 10000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

    ASSERT_EQ_INT(0, telemetry_format_lcd(line1, line2, sizeof(line1), &ctx, &s));
    ASSERT_EQ_STR("SLEEP MODE 00:15", line1);
    ASSERT_EQ_STR("D:150cm L:000%  ", line2);

    ASSERT_TRUE(telemetry_format_uart_status(uart, sizeof(uart), 10000U, &ctx, &s) > 0);
    ASSERT_EQ_STR("TICK=10000,STATE=LOW_POWER_SLEEP,DIST=150,LUX_ADC=2005,PWM=0,TMR=15", uart);
    return 0;
}

int main(void) {
    printf("Running low-power sleep & wakeup host tests:\n");
    RUN_TEST(test_fsm_away_timeout_transitions_any_awake_state_to_sleep);
    RUN_TEST(test_fsm_break_to_sleep_resets_timer_to_work_duration);
    RUN_TEST(test_fsm_away_hysteresis_and_proximity_wakeup_to_paused_idle);
    RUN_TEST(test_fsm_button_wakes_sleep_into_paused_idle_and_resumes);
    RUN_TEST(test_telemetry_formats_sleep_mode_lcd_and_uart);
    TEST_SUMMARY();
}
