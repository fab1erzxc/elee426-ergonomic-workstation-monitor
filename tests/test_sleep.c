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
    ASSERT_EQ_INT(10, ctx.outputs.lamp_pwm_pct);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);
    fsm_step(&ctx, &s, 9200U);
    fsm_step(&ctx, &s, 9400U);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);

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
    ASSERT_EQ_INT(1469, pomodoro_remaining_sec(&ctx.pomodoro));
    ASSERT_EQ_INT(10, ctx.outputs.lamp_pwm_pct);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

    /* Pausing in sleep does not continue decrementing timer */
    s = make_sample(0U, false, 2000U, 36000U);
    fsm_step(&ctx, &s, 36000U);
    ASSERT_EQ_INT(1469, pomodoro_remaining_sec(&ctx.pomodoro));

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
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 1000U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(70U, true, 1000U, 1500000U);
    fsm_step(&ctx, &s, 1500000U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    ASSERT_EQ_INT(300, pomodoro_remaining_sec(&ctx.pomodoro));

    s = make_sample(140U, true, 1000U, 1500200U);
    fsm_step(&ctx, &s, 1500200U);
    s = make_sample(140U, true, 1000U, 1530200U);
    fsm_step(&ctx, &s, 1530200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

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
    ASSERT_EQ_INT(15, ctx.outputs.lamp_pwm_pct); /* slews down toward 0%, never toward dark 100% */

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
    ASSERT_EQ_INT(20, pomodoro_remaining_sec(&ctx.pomodoro));

    s = make_sample(150U, true, 2005U, 5200U);
    fsm_step(&ctx, &s, 5200U);
    s = make_sample(150U, true, 2005U, 13200U);
    fsm_step(&ctx, &s, 13200U);
    fsm_step(&ctx, &s, 13400U);
    fsm_step(&ctx, &s, 13600U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);
    ASSERT_EQ_INT(12, pomodoro_remaining_sec(&ctx.pomodoro));

    /* Return at 109 cm (< 110 cm) wakes immediately into paused IDLE with adaptive light & backlight */
    s = make_sample(109U, true, 2005U, 20000U);
    fsm_step(&ctx, &s, 20000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(12, pomodoro_remaining_sec(&ctx.pomodoro));
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);
    ASSERT_EQ_INT(5, ctx.outputs.lamp_pwm_pct);

    /* Timer stays paused in IDLE until user presses button */
    s = make_sample(80U, true, 2005U, 23000U);
    fsm_step(&ctx, &s, 23000U);
    ASSERT_EQ_INT(12, pomodoro_remaining_sec(&ctx.pomodoro));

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
    ASSERT_EQ_INT(19, pomodoro_remaining_sec(&ctx.pomodoro));

    s = make_sample(150U, true, 2005U, 6200U);
    fsm_step(&ctx, &s, 6200U);
    s = make_sample(150U, true, 2005U, 14200U);
    fsm_step(&ctx, &s, 14200U);
    fsm_step(&ctx, &s, 14400U);
    fsm_step(&ctx, &s, 14600U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);
    ASSERT_EQ_INT(11, pomodoro_remaining_sec(&ctx.pomodoro));

    /* Short button press wakes into paused IDLE preserving 11 s (does NOT auto-start work) */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 20000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(11, pomodoro_remaining_sec(&ctx.pomodoro));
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
    ASSERT_EQ_INT(10, pomodoro_remaining_sec(&ctx.pomodoro));

    /* Long hold in sleep also wakes into paused IDLE preserving remaining seconds */
    ctx.state = STATE_LOW_POWER_SLEEP;
    ctx.outputs.lcd_backlight = false;
    fsm_handle_button(&ctx, BTN_EVENT_LONG_HOLD, 30000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(10, pomodoro_remaining_sec(&ctx.pomodoro));
    ASSERT_TRUE(ctx.outputs.lcd_backlight);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    return 0;
}

static int test_fsm_normal_break_sleep_wake_starts_full_work_session(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Normal profile (1500 s work, 300 s break, 30 s away): finish work -> enter BREAK_TIME */
    fsm_init(&ctx, false);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(70U, true, 2005U, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sample(70U, true, 2005U, 1500000U);
    fsm_step(&ctx, &s, 1500000U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    ASSERT_EQ_INT(300, pomodoro_remaining_sec(&ctx.pomodoro));

    /* Walk away 60 s into break -> after 30 s away (t=1590200) enters sleep */
    s = make_sample(70U, true, 2005U, 1560000U);
    fsm_step(&ctx, &s, 1560000U);
    ASSERT_EQ_INT(240, pomodoro_remaining_sec(&ctx.pomodoro));

    s = make_sample(150U, true, 2005U, 1560200U);
    fsm_step(&ctx, &s, 1560200U);
    s = make_sample(150U, true, 2005U, 1590200U);
    fsm_step(&ctx, &s, 1590200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);

    /* Wake via proximity into IDLE -> short press starts a FULL 1500 s work session (not leftover break) */
    s = make_sample(70U, true, 2005U, 1600000U);
    fsm_step(&ctx, &s, 1600000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(1500, pomodoro_remaining_sec(&ctx.pomodoro));

    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 1600200U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    ASSERT_EQ_INT(1500, pomodoro_remaining_sec(&ctx.pomodoro));

    s = make_sample(70U, true, 2005U, 1605200U);
    fsm_step(&ctx, &s, 1605200U);
    ASSERT_EQ_INT(1495, pomodoro_remaining_sec(&ctx.pomodoro));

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
    s = make_sample(150U, true, 2005U, 10200U);
    fsm_step(&ctx, &s, 10200U);
    s = make_sample(150U, true, 2005U, 10400U);
    fsm_step(&ctx, &s, 10400U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

    ASSERT_EQ_INT(0, telemetry_format_lcd(line1, line2, sizeof(line1), &ctx, &s));
    ASSERT_EQ_STR("SLEEP MODE 00:15", line1);
    ASSERT_EQ_STR("D:150cm L:000%  ", line2);

    ASSERT_TRUE(telemetry_format_uart_status(uart, sizeof(uart), 10400U, &ctx, &s) > 0);
    ASSERT_EQ_STR("TICK=10400,STATE=LOW_POWER_SLEEP,DIST=150,LUX_ADC=2005,PWM=0,TMR=15", uart);
    return 0;
}

static int test_fsm_step_reports_away_sleep_and_both_wake_causes(void) {
    SystemContext_t ctx;
    SensorData_t s;
    FsmEvent_t evt;

    /* Away timeout from WORK_FOCUS -> LOW_POWER_SLEEP (AWAY_TIMEOUT) */
    fsm_init(&ctx, true);
    evt = fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    ASSERT_EQ_INT(FSM_CAUSE_SHORT_PRESS_START, evt.cause);

    s = make_sample(150U, true, 2005U, 1000U);
    evt = fsm_step(&ctx, &s, 1000U);
    ASSERT_EQ_INT(FSM_CAUSE_NONE, evt.cause);

    s = make_sample(150U, true, 2005U, 9000U);
    evt = fsm_step(&ctx, &s, 9000U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, evt.from_state);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_AWAY_TIMEOUT, evt.cause);

    /* Staying in hysteresis during sleep reports no transition */
    s = make_sample(115U, true, 2005U, 10000U);
    evt = fsm_step(&ctx, &s, 10000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.from_state);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_NONE, evt.cause);

    /* Proximity wake: LOW_POWER_SLEEP -> IDLE (PROXIMITY_WAKE) */
    s = make_sample(70U, true, 2005U, 11000U);
    evt = fsm_step(&ctx, &s, 11000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.from_state);
    ASSERT_EQ_INT(STATE_IDLE, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_PROXIMITY_WAKE, evt.cause);

    /* Enter sleep again, then button wake while still away -> BUTTON_WAKE */
    s = make_sample(150U, true, 2005U, 12000U);
    fsm_step(&ctx, &s, 12000U);
    s = make_sample(150U, true, 2005U, 20000U);
    evt = fsm_step(&ctx, &s, 20000U);
    ASSERT_EQ_INT(STATE_IDLE, evt.from_state);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_AWAY_TIMEOUT, evt.cause);

    evt = fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 21000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.from_state);
    ASSERT_EQ_INT(STATE_IDLE, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_BUTTON_WAKE, evt.cause);

    /* Subsequent step on same tick does not re-emit wake */
    evt = fsm_step(&ctx, &s, 21000U);
    ASSERT_EQ_INT(STATE_IDLE, evt.from_state);
    ASSERT_EQ_INT(STATE_IDLE, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_NONE, evt.cause);

    /* Coinciding work completion and away timeout emit WORK_COMPLETED first, then AWAY_TIMEOUT */
    fsm_init(&ctx, true);
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 0U);
    s = make_sample(150U, true, 2005U, 17000U);
    fsm_step(&ctx, &s, 17000U); /* 17 s elapsed (8 s left), away starts at 17000 */
    s = make_sample(150U, true, 2005U, 25000U);
    evt = fsm_step(&ctx, &s, 25000U); /* work completes AND away == 8 s */
    ASSERT_EQ_INT(STATE_WORK_FOCUS, evt.from_state);
    ASSERT_EQ_INT(STATE_BREAK_TIME, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_WORK_COMPLETED, evt.cause);

    s = make_sample(150U, true, 2005U, 25200U);
    evt = fsm_step(&ctx, &s, 25200U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, evt.from_state);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_AWAY_TIMEOUT, evt.cause);

    return 0;
}

static void enter_posture_warning(SystemContext_t *ctx, SensorData_t *s) {
    fsm_init(ctx, true);
    *s = make_sample(30U, true, 1000U, 0U);
    fsm_step(ctx, s, 0U);
    *s = make_sample(30U, true, 1000U, 3000U);
    fsm_step(ctx, s, 3000U);
}

static int test_fsm_away_during_posture_warning_silences_alert_and_sleeps(void) {
    SystemContext_t ctx;
    SensorData_t s;
    FsmEvent_t evt;

    /* Enter POSTURE_WARNING in demo mode (3 s grace) */
    enter_posture_warning(&ctx, &s);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_TRUE(ctx.outputs.red_led);
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    /* Next control tick in ZONE_AWAY silences red LED & buzzer immediately while away timer runs */
    s = make_sample(135U, true, 1000U, 3200U);
    evt = fsm_step(&ctx, &s, 3200U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_EQ_INT(FSM_CAUSE_NONE, evt.cause);
    ASSERT_TRUE(ctx.away_active);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);

    /* Still silent before 8 s away timeout */
    s = make_sample(135U, true, 1000U, 11000U);
    fsm_step(&ctx, &s, 11000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* At 8 s away timeout (t=11200) enters LOW_POWER_SLEEP */
    s = make_sample(135U, true, 1000U, 11200U);
    evt = fsm_step(&ctx, &s, 11200U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, evt.from_state);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_AWAY_TIMEOUT, evt.cause);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* Returning < 45 cm before away timeout expires resumes the warning alert */
    enter_posture_warning(&ctx, &s);
    s = make_sample(135U, true, 1000U, 3200U);
    fsm_step(&ctx, &s, 3200U);
    ASSERT_FALSE(ctx.outputs.red_led);

    s = make_sample(30U, true, 1000U, 4000U);
    fsm_step(&ctx, &s, 4000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_FALSE(ctx.away_active);
    ASSERT_TRUE(ctx.outputs.red_led);

    return 0;
}

static int test_sensors_and_fsm_wake_on_first_valid_poll_after_timeout_streak(void) {
    DistanceFilter_t filter;
    SensorData_t s;
    SystemContext_t ctx;
    FsmEvent_t evt;

    /* Case 1: sustained timeout streak -> sleep -> 1 sleep poll wakes */
    sensors_filter_init(&filter);
    sensors_init_sample(&s);
    fsm_init(&ctx, true);

    sensors_update(&s, &filter, 0U, false, 2000U, 0U);
    sensors_update(&s, &filter, 0U, false, 2000U, 100U);
    sensors_update(&s, &filter, 0U, false, 2000U, 200U);
    ASSERT_FALSE(s.distance_valid);

    fsm_step(&ctx, &s, 200U);
    s.timestamp_ms = 8200U;
    evt = fsm_step(&ctx, &s, 8200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_AWAY_TIMEOUT, evt.cause);

    /* Sleep-mode timeout polls stay invalid and keep sleep active */
    sensors_update_sleep(&s, &filter, 0U, false, 2000U, 9200U);
    ASSERT_FALSE(s.distance_valid);
    evt = fsm_step(&ctx, &s, 9400U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);

    /* One valid normal-zone sleep poll + one control tick wakes immediately */
    sensors_update_sleep(&s, &filter, 70U, true, 2000U, 10200U);
    ASSERT_TRUE(s.distance_valid);
    ASSERT_EQ_INT(70, s.distance_cm);

    evt = fsm_step(&ctx, &s, 10400U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.from_state);
    ASSERT_EQ_INT(STATE_IDLE, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_PROXIMITY_WAKE, evt.cause);

    /* Case 2: valid >120 cm away streak -> sleep -> 1 sleep poll wakes */
    sensors_filter_init(&filter);
    sensors_init_sample(&s);
    fsm_init(&ctx, true);

    sensors_update(&s, &filter, 150U, true, 2000U, 0U);
    sensors_update(&s, &filter, 150U, true, 2000U, 100U);
    sensors_update(&s, &filter, 150U, true, 2000U, 200U);
    fsm_step(&ctx, &s, 200U);
    s.timestamp_ms = 8200U;
    evt = fsm_step(&ctx, &s, 8200U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, evt.to_state);

    sensors_update_sleep(&s, &filter, 70U, true, 2000U, 9200U);
    ASSERT_TRUE(s.distance_valid);
    ASSERT_EQ_INT(70, s.distance_cm);
    evt = fsm_step(&ctx, &s, 9400U);
    ASSERT_EQ_INT(STATE_IDLE, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_PROXIMITY_WAKE, evt.cause);

    /* Awake median-3 still rejects a single glitch after a timeout streak */
    sensors_filter_init(&filter);
    sensors_init_sample(&s);
    sensors_update(&s, &filter, 0U, false, 2000U, 0U);
    sensors_update(&s, &filter, 0U, false, 2000U, 100U);
    sensors_update(&s, &filter, 0U, false, 2000U, 200U);
    sensors_update(&s, &filter, 30U, true, 2000U, 300U);
    ASSERT_FALSE(s.distance_valid);

    return 0;
}

static int test_fsm_sleep_entry_ramps_lamp_to_zero_within_4s_and_stays_zero(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    /* Ramp lamp up to 100% in dark room (lux_adc = 3950) */
    uint32_t t = 0U;
    for (uint8_t i = 0U; i < 20U; i++) {
        s = make_sample(70U, true, 3950U, t);
        fsm_step(&ctx, &s, t);
        t += TASK_PERIOD_CONTROL_MS;
    }
    ASSERT_EQ_INT(100, ctx.outputs.lamp_pwm_pct);

    /* Walk away for 8 s -> sleep entry at t_sleep_entry starts slew ramp instead of snapping to 0 */
    s = make_sample(150U, true, 3950U, t);
    fsm_step(&ctx, &s, t);
    uint32_t t_sleep_entry = t + AWAY_TIMEOUT_DEMO_MS;
    s = make_sample(150U, true, 3950U, t_sleep_entry);
    fsm_step(&ctx, &s, t_sleep_entry);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_EQ_INT(95, ctx.outputs.lamp_pwm_pct);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.lcd_backlight);

    /* Subsequent 200 ms sleep ticks ramp down 5% per tick and reach 0% within 4 s */
    uint8_t prev_pwm = ctx.outputs.lamp_pwm_pct;
    for (uint32_t dt = TASK_PERIOD_CONTROL_MS; dt <= 3800U; dt += TASK_PERIOD_CONTROL_MS) {
        s = make_sample(150U, true, 3950U, t_sleep_entry + dt);
        fsm_step(&ctx, &s, t_sleep_entry + dt);
        ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
        ASSERT_EQ_INT(prev_pwm - LAMP_SLEW_STEP_PCT, ctx.outputs.lamp_pwm_pct);
        prev_pwm = ctx.outputs.lamp_pwm_pct;
    }
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);

    /* Stays at 0% on every later sleep tick, even while room remains dark */
    for (uint32_t dt = 4000U; dt <= 5000U; dt += TASK_PERIOD_CONTROL_MS) {
        s = make_sample(150U, true, 3950U, t_sleep_entry + dt);
        fsm_step(&ctx, &s, t_sleep_entry + dt);
        ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);
    }

    return 0;
}

int main(void) {
    printf("Running low-power sleep & wakeup host tests:\n");
    RUN_TEST(test_fsm_away_timeout_transitions_any_awake_state_to_sleep);
    RUN_TEST(test_fsm_away_hysteresis_and_proximity_wakeup_to_paused_idle);
    RUN_TEST(test_fsm_button_wakes_sleep_into_paused_idle_and_resumes);
    RUN_TEST(test_fsm_normal_break_sleep_wake_starts_full_work_session);
    RUN_TEST(test_telemetry_formats_sleep_mode_lcd_and_uart);
    RUN_TEST(test_fsm_step_reports_away_sleep_and_both_wake_causes);
    RUN_TEST(test_fsm_away_during_posture_warning_silences_alert_and_sleeps);
    RUN_TEST(test_sensors_and_fsm_wake_on_first_valid_poll_after_timeout_streak);
    RUN_TEST(test_fsm_sleep_entry_ramps_lamp_to_zero_within_4s_and_stays_zero);
    TEST_SUMMARY();
}
