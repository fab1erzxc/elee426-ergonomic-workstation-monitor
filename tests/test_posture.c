#include "test_runner.h"
#include "config.h"
#include "types.h"
#include "echo_capture.h"
#include "sensors.h"
#include "fsm.h"
#include "actuators.h"
#include "telemetry.h"

static int test_sensors_pulse_us_to_cm_converts_valid_and_rejects_timeouts(void) {
    uint16_t dist_cm = 0U;

    ASSERT_TRUE(sensors_pulse_us_to_cm(2610U, &dist_cm));
    ASSERT_EQ_INT(45, dist_cm);

    ASSERT_TRUE(sensors_pulse_us_to_cm(5800U, &dist_cm));
    ASSERT_EQ_INT(100, dist_cm);

    ASSERT_FALSE(sensors_pulse_us_to_cm(0U, &dist_cm));
    ASSERT_FALSE(sensors_pulse_us_to_cm(30U, &dist_cm));
    ASSERT_FALSE(sensors_pulse_us_to_cm(30000U, &dist_cm));
    ASSERT_FALSE(sensors_pulse_us_to_cm(2000U, NULL));
    return 0;
}

static int test_sensors_median3_rejects_single_spike_low_and_high(void) {
    DistanceFilter_t filter;
    SensorData_t data;
    sensors_filter_init(&filter);
    sensors_init_sample(&data);

    /* Steady 70 cm, then 15 cm spike, then 72 cm -> median is 70 cm */
    sensors_update(&data, &filter, 70U, true, 1200U, 100U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(70, data.distance_cm);

    sensors_update(&data, &filter, 15U, true, 1200U, 200U);
    sensors_update(&data, &filter, 72U, true, 1250U, 300U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(70, data.distance_cm);
    ASSERT_EQ_INT(1250, data.lux_adc);
    ASSERT_EQ_INT(300, data.timestamp_ms);

    /* Next reading 350 cm high spike -> [15, 72, 350] -> median is 72 cm */
    sensors_update(&data, &filter, 350U, true, 1300U, 400U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(72, data.distance_cm);

    /* Next reading 74 cm -> [72, 350, 74] -> median is 74 cm */
    sensors_update(&data, &filter, 74U, true, 5000U, 500U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(74, data.distance_cm);
    ASSERT_EQ_INT(4095, data.lux_adc);
    return 0;
}

static int test_sensors_median3_rejects_isolated_timeout_and_flags_sustained_timeouts(void) {
    DistanceFilter_t filter;
    SensorData_t data;
    sensors_filter_init(&filter);
    sensors_init_sample(&data);

    /* [68, TIMEOUT, 70] -> isolated timeout rejected, median is 70 cm */
    sensors_update(&data, &filter, 68U, true, 1000U, 100U);
    sensors_update(&data, &filter, 0U, false, 1000U, 200U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(68, data.distance_cm);

    sensors_update(&data, &filter, 70U, true, 1000U, 300U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(70, data.distance_cm);

    /* [TIMEOUT, 70, 72] -> median 72 cm; then [70, 72, TIMEOUT] -> still valid 72 cm */
    sensors_update(&data, &filter, 72U, true, 1000U, 400U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(72, data.distance_cm);

    sensors_update(&data, &filter, 0U, false, 1000U, 500U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(72, data.distance_cm);

    /* Second consecutive timeout -> [72, TIMEOUT, TIMEOUT] -> sustained timeout */
    sensors_update(&data, &filter, 0U, false, 1000U, 600U);
    ASSERT_FALSE(data.distance_valid);
    ASSERT_EQ_INT(0, data.distance_cm);

    /* Recovery after timeouts: [TIMEOUT, 65, 66] -> median is 66 cm, valid */
    sensors_update(&data, &filter, 65U, true, 1000U, 700U);
    sensors_update(&data, &filter, 66U, true, 1000U, 800U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(66, data.distance_cm);
    return 0;
}

static int test_echo_capture_normal_pulse_and_single_wrap(void) {
    EchoCapture_t cap;
    uint16_t pulse_us = 0U;

    echo_capture_init(&cap);
    ASSERT_FALSE(echo_capture_take(&cap, &pulse_us));

    /* Normal pulse without wrap: 1000 -> 5060 = 4060 us (~70 cm) */
    echo_capture_arm(&cap);
    echo_capture_edge(&cap, true, 1000U);
    echo_capture_edge(&cap, false, 5060U);
    ASSERT_TRUE(echo_capture_take(&cap, &pulse_us));
    ASSERT_EQ_INT(4060, pulse_us);

    /* Valid pulse wrapping once across 0xFFFF: 60000 -> 1 OVF -> 4464 = 10000 us */
    echo_capture_arm(&cap);
    echo_capture_edge(&cap, true, 60000U);
    echo_capture_overflow(&cap);
    echo_capture_edge(&cap, false, 4464U);
    ASSERT_TRUE(echo_capture_take(&cap, &pulse_us));
    ASSERT_EQ_INT(10000, pulse_us);

    /* Pulse longer than one full 16-bit wrap (1 OVF with cnt >= rise_ticks) is rejected */
    echo_capture_arm(&cap);
    echo_capture_edge(&cap, true, 1000U);
    echo_capture_overflow(&cap);
    echo_capture_edge(&cap, false, 1500U);
    ASSERT_FALSE(echo_capture_take(&cap, &pulse_us));

    return 0;
}

static int test_echo_capture_double_wrap_abort_rearm_and_stale(void) {
    EchoCapture_t cap;
    uint16_t pulse_us = 0U;

    echo_capture_init(&cap);

    /* Double-wrap abort: stuck-high echo sees 2 overflows -> aborts, late edges ignored until re-arm */
    echo_capture_arm(&cap);
    echo_capture_edge(&cap, true, 5000U);
    echo_capture_overflow(&cap);
    echo_capture_overflow(&cap);
    echo_capture_edge(&cap, false, 6000U);
    echo_capture_edge(&cap, true, 7000U);
    echo_capture_edge(&cap, false, 9000U);
    ASSERT_FALSE(echo_capture_take(&cap, &pulse_us));

    /* Overflow while waiting for rising edge does not corrupt the subsequent pulse */
    echo_capture_arm(&cap);
    echo_capture_overflow(&cap);
    echo_capture_edge(&cap, true, 1000U);
    echo_capture_edge(&cap, false, 3000U);
    ASSERT_TRUE(echo_capture_take(&cap, &pulse_us));
    ASSERT_EQ_INT(2000, pulse_us);

    /* Re-arm mid-pulse: old rising edge before re-arm is discarded, old fall ignored in WAIT_RISING */
    echo_capture_arm(&cap);
    echo_capture_edge(&cap, true, 2000U);
    echo_capture_arm(&cap); /* re-armed before previous pulse completed */
    echo_capture_edge(&cap, false, 2500U); /* late falling edge from previous pulse */
    ASSERT_FALSE(echo_capture_take(&cap, &pulse_us));
    /* New cycle pulse completes cleanly */
    echo_capture_edge(&cap, true, 3000U);
    echo_capture_edge(&cap, false, 6480U);
    ASSERT_TRUE(echo_capture_take(&cap, &pulse_us));
    ASSERT_EQ_INT(3480, pulse_us);

    /* Stale pulse: take() consumes it once; and arm() discards unread pulse from previous cycle */
    ASSERT_FALSE(echo_capture_take(&cap, &pulse_us));

    echo_capture_arm(&cap);
    echo_capture_edge(&cap, true, 100U);
    echo_capture_edge(&cap, false, 2100U);
    echo_capture_arm(&cap); /* next cycle armed without reading previous 2000 us pulse */
    ASSERT_FALSE(echo_capture_take(&cap, &pulse_us));

    return 0;
}

static int test_fsm_classifies_distance_zones_at_exact_boundaries(void) {
    ASSERT_EQ_INT(ZONE_TOO_CLOSE, fsm_classify_distance(0U, true));
    ASSERT_EQ_INT(ZONE_TOO_CLOSE, fsm_classify_distance(44U, true));
    ASSERT_EQ_INT(ZONE_NORMAL, fsm_classify_distance(45U, true));
    ASSERT_EQ_INT(ZONE_NORMAL, fsm_classify_distance(110U, true));
    ASSERT_EQ_INT(ZONE_HYSTERESIS, fsm_classify_distance(111U, true));
    ASSERT_EQ_INT(ZONE_HYSTERESIS, fsm_classify_distance(120U, true));
    ASSERT_EQ_INT(ZONE_AWAY, fsm_classify_distance(121U, true));
    ASSERT_EQ_INT(ZONE_AWAY, fsm_classify_distance(60U, false));
    return 0;
}

static SensorData_t make_sensor_sample(uint16_t dist_cm, bool valid, uint32_t now_ms) {
    SensorData_t s;
    s.distance_cm = dist_cm;
    s.distance_valid = valid;
    s.lux_adc = 0U;
    s.timestamp_ms = now_ms;
    return s;
}

static int test_fsm_posture_grace_period_demo_and_normal_modes(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Demo mode: 3 s grace from IDLE */
    fsm_init(&ctx, true);
    s = make_sensor_sample(40U, true, 1000U);
    fsm_step(&ctx, &s, 1000U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.red_led);

    s = make_sensor_sample(40U, true, 3800U);
    fsm_step(&ctx, &s, 3800U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);

    s = make_sensor_sample(40U, true, 4000U);
    fsm_step(&ctx, &s, 4000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_EQ_INT(STATE_IDLE, ctx.prev_state);
    ASSERT_FALSE(ctx.outputs.green_led);
    ASSERT_TRUE(ctx.outputs.red_led);

    /* Normal mode: 10 s grace from WORK_FOCUS */
    fsm_init(&ctx, false);
    ctx.state = STATE_WORK_FOCUS;
    s = make_sensor_sample(35U, true, 5000U);
    fsm_step(&ctx, &s, 5000U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);

    s = make_sensor_sample(35U, true, 14800U);
    fsm_step(&ctx, &s, 14800U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);

    s = make_sensor_sample(35U, true, 15000U);
    fsm_step(&ctx, &s, 15000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.prev_state);
    return 0;
}

static int test_fsm_normal_and_hysteresis_reset_grace_and_away_counters(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);

    /* Sit too close for 2.6 s (< 3 s grace), then enter 115 cm hysteresis -> resets grace */
    s = make_sensor_sample(40U, true, 1000U);
    fsm_step(&ctx, &s, 1000U);
    s = make_sensor_sample(40U, true, 3600U);
    fsm_step(&ctx, &s, 3600U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);

    s = make_sensor_sample(115U, true, 3800U);
    fsm_step(&ctx, &s, 3800U);
    ASSERT_FALSE(ctx.posture_bad_active);
    ASSERT_FALSE(ctx.away_active);
    ASSERT_TRUE(ctx.outputs.green_led);

    /* Returning too close requires a full fresh 3 s grace window */
    s = make_sensor_sample(40U, true, 4000U);
    fsm_step(&ctx, &s, 4000U);
    s = make_sensor_sample(40U, true, 6800U);
    fsm_step(&ctx, &s, 6800U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);

    s = make_sensor_sample(40U, true, 7000U);
    fsm_step(&ctx, &s, 7000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);

    /* Away tracking starts when > 120 cm and resets in 45..110 cm normal zone */
    fsm_init(&ctx, true);
    s = make_sensor_sample(140U, true, 1000U);
    fsm_step(&ctx, &s, 1000U);
    ASSERT_TRUE(ctx.away_active);

    s = make_sensor_sample(70U, true, 1200U);
    fsm_step(&ctx, &s, 1200U);
    ASSERT_FALSE(ctx.away_active);
    ASSERT_TRUE(ctx.outputs.green_led);
    return 0;
}

static int test_fsm_posture_warning_emits_double_beep_every_5s(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    /* Start < 45 cm at t=1000 -> enters POSTURE_WARNING at t=4000 */
    s = make_sensor_sample(30U, true, 1000U);
    fsm_step(&ctx, &s, 1000U);
    s = make_sensor_sample(30U, true, 4000U);
    fsm_step(&ctx, &s, 4000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);

    /* First double-beep cycle: ON at +0, OFF at +200, ON at +400, OFF at +600..+4800 */
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 4200U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 4400U);
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 4600U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 8800U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* Second cycle at +5000 ms (t=9000): ON at 9000, OFF at 9200, ON at 9400, OFF at 9600 */
    fsm_step(&ctx, &s, 9000U);
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 9200U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 9400U);
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 9600U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* Jittered entry at t=1005 -> next grid ticks at 1200, 1400, 1600 remain clean */
    fsm_init(&ctx, true);
    s = make_sensor_sample(30U, true, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sensor_sample(30U, true, 3005U);
    fsm_step(&ctx, &s, 3005U);
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 3200U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 3400U);
    ASSERT_TRUE(ctx.outputs.buzzer_active);

    fsm_step(&ctx, &s, 3600U);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    return 0;
}

static int test_fsm_restores_prev_state_when_returning_to_45_to_120cm(void) {
    SystemContext_t ctx;
    SensorData_t s;

    /* Case 1: IDLE -> POSTURE_WARNING -> HYSTERESIS (115 cm) -> IDLE */
    fsm_init(&ctx, true);
    s = make_sensor_sample(30U, true, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sensor_sample(30U, true, 3000U);
    fsm_step(&ctx, &s, 3000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);

    s = make_sensor_sample(115U, true, 3200U);
    fsm_step(&ctx, &s, 3200U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* Case 2: WORK_FOCUS -> POSTURE_WARNING -> NORMAL (65 cm) -> WORK_FOCUS */
    fsm_init(&ctx, true);
    ctx.state = STATE_WORK_FOCUS;
    s = make_sensor_sample(25U, true, 1000U);
    fsm_step(&ctx, &s, 1000U);
    s = make_sensor_sample(25U, true, 4000U);
    fsm_step(&ctx, &s, 4000U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, ctx.state);

    s = make_sensor_sample(65U, true, 4200U);
    fsm_step(&ctx, &s, 4200U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, ctx.state);
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    return 0;
}

static int test_fsm_ignores_too_close_during_break_and_sleep(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    ctx.state = STATE_BREAK_TIME;
    s = make_sensor_sample(20U, true, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sensor_sample(20U, true, 5000U);
    fsm_step(&ctx, &s, 5000U);
    ASSERT_EQ_INT(STATE_BREAK_TIME, ctx.state);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    fsm_init(&ctx, true);
    ctx.state = STATE_LOW_POWER_SLEEP;
    s = make_sensor_sample(150U, true, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sensor_sample(150U, true, 5000U);
    fsm_step(&ctx, &s, 5000U);
    ASSERT_EQ_INT(STATE_LOW_POWER_SLEEP, ctx.state);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);

    /* Returning < 110 cm (e.g. 20 cm) wakes to IDLE without triggering an immediate alert */
    s = make_sensor_sample(20U, true, 5200U);
    fsm_step(&ctx, &s, 5200U);
    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    return 0;
}

static int test_telemetry_formats_posture_warning_lcd_and_uart(void) {
    SystemContext_t ctx;
    SensorData_t s;
    char line1[17];
    char line2[17];
    char uart[128];

    fsm_init(&ctx, true);
    s = make_sensor_sample(32U, true, 0U);
    fsm_step(&ctx, &s, 0U);
    s = make_sensor_sample(32U, true, 3000U);
    fsm_step(&ctx, &s, 3000U);

    ASSERT_EQ_INT(0, telemetry_format_lcd(line1, line2, sizeof(line1), &ctx, &s));
    ASSERT_EQ_STR("POSTURE! 00:25  ", line1);
    ASSERT_EQ_STR("D:032cm L:000%  ", line2);

    ASSERT_TRUE(telemetry_format_uart_status(uart, sizeof(uart), 3000U, &ctx, &s) > 0);
    ASSERT_EQ_STR("TICK=3000,STATE=POSTURE_WARNING,DIST=32,LUX_ADC=0,PWM=0,TMR=25", uart);
    return 0;
}

static int test_fsm_step_reports_posture_transition_events(void) {
    SystemContext_t ctx;
    SensorData_t s;
    FsmEvent_t evt;

    /* IDLE -> POSTURE_WARNING (POSTURE_GRACE_EXPIRED) -> IDLE (POSTURE_RECOVERED) */
    fsm_init(&ctx, true);
    s = make_sensor_sample(30U, true, 0U);
    evt = fsm_step(&ctx, &s, 0U);
    ASSERT_EQ_INT(STATE_IDLE, evt.from_state);
    ASSERT_EQ_INT(STATE_IDLE, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_NONE, evt.cause);

    s = make_sensor_sample(30U, true, 3000U);
    evt = fsm_step(&ctx, &s, 3000U);
    ASSERT_EQ_INT(STATE_IDLE, evt.from_state);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_POSTURE_GRACE_EXPIRED, evt.cause);

    s = make_sensor_sample(115U, true, 3200U);
    evt = fsm_step(&ctx, &s, 3200U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, evt.from_state);
    ASSERT_EQ_INT(STATE_IDLE, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_POSTURE_RECOVERED, evt.cause);

    /* WORK_FOCUS -> POSTURE_WARNING -> WORK_FOCUS */
    fsm_handle_button(&ctx, BTN_EVENT_SHORT_PRESS, 4000U);
    s = make_sensor_sample(30U, true, 4000U);
    evt = fsm_step(&ctx, &s, 4000U);
    ASSERT_EQ_INT(FSM_CAUSE_NONE, evt.cause);

    s = make_sensor_sample(30U, true, 7000U);
    evt = fsm_step(&ctx, &s, 7000U);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, evt.from_state);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_POSTURE_GRACE_EXPIRED, evt.cause);

    s = make_sensor_sample(70U, true, 7200U);
    evt = fsm_step(&ctx, &s, 7200U);
    ASSERT_EQ_INT(STATE_POSTURE_WARNING, evt.from_state);
    ASSERT_EQ_INT(STATE_WORK_FOCUS, evt.to_state);
    ASSERT_EQ_INT(FSM_CAUSE_POSTURE_RECOVERED, evt.cause);

    return 0;
}

int main(void) {
    printf("Running posture monitoring host tests:\n");
    RUN_TEST(test_sensors_pulse_us_to_cm_converts_valid_and_rejects_timeouts);
    RUN_TEST(test_sensors_median3_rejects_single_spike_low_and_high);
    RUN_TEST(test_sensors_median3_rejects_isolated_timeout_and_flags_sustained_timeouts);
    RUN_TEST(test_echo_capture_normal_pulse_and_single_wrap);
    RUN_TEST(test_echo_capture_double_wrap_abort_rearm_and_stale);
    RUN_TEST(test_fsm_classifies_distance_zones_at_exact_boundaries);
    RUN_TEST(test_fsm_posture_grace_period_demo_and_normal_modes);
    RUN_TEST(test_fsm_normal_and_hysteresis_reset_grace_and_away_counters);
    RUN_TEST(test_fsm_posture_warning_emits_double_beep_every_5s);
    RUN_TEST(test_fsm_restores_prev_state_when_returning_to_45_to_120cm);
    RUN_TEST(test_fsm_ignores_too_close_during_break_and_sleep);
    RUN_TEST(test_telemetry_formats_posture_warning_lcd_and_uart);
    RUN_TEST(test_fsm_step_reports_posture_transition_events);
    TEST_SUMMARY();
}
