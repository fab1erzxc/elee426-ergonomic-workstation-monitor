#include "test_runner.h"
#include "config.h"
#include "types.h"
#include "fsm.h"
#include "telemetry.h"
#include "sensors.h"
#include "actuators.h"

static int test_fsm_initializes_to_idle_with_liveness_outputs(void) {
    SystemContext_t ctx;
    SensorData_t sensors = { .distance_cm = 70U, .lux_adc = 0U, .timestamp_ms = 0U, .distance_valid = true };

    fsm_init(&ctx, true);
    fsm_step(&ctx, &sensors, 0U);

    ASSERT_EQ_INT(STATE_IDLE, ctx.state);
    ASSERT_EQ_INT(STATE_IDLE, ctx.prev_state);
    ASSERT_EQ_INT(25, pomodoro_remaining_sec(&ctx.pomodoro));
    ASSERT_TRUE(pomodoro_is_demo_mode(&ctx.pomodoro));
    ASSERT_TRUE(ctx.outputs.green_led);
    ASSERT_FALSE(ctx.outputs.red_led);
    ASSERT_FALSE(ctx.outputs.buzzer_active);
    ASSERT_TRUE(ctx.outputs.lcd_backlight);
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);
    return 0;
}

static int test_telemetry_formats_idle_uart_heartbeat(void) {
    char buf[128];
    SystemContext_t ctx;
    SensorData_t sensors = { .distance_cm = 62U, .lux_adc = 2048U, .timestamp_ms = 1000U, .distance_valid = true };

    fsm_init(&ctx, true);
    int len = telemetry_format_uart_status(buf, sizeof(buf), 1000U, &ctx, &sensors);

    ASSERT_TRUE(len > 0);
    ASSERT_EQ_STR("TICK=1000,STATE=IDLE,DIST=62,LUX_ADC=2048,PWM=0,TMR=25", buf);
    return 0;
}

static int test_telemetry_formats_initial_idle_lcd_lines(void) {
    char line1[17];
    char line2[17];
    SystemContext_t ctx;
    SensorData_t sensors = { .distance_cm = 62U, .lux_adc = 2048U, .timestamp_ms = 0U, .distance_valid = true };

    fsm_init(&ctx, true);
    int rc = telemetry_format_lcd(line1, line2, sizeof(line1), &ctx, &sensors);

    ASSERT_EQ_INT(0, rc);
    ASSERT_EQ_STR("IDLE     00:25  ", line1);
    ASSERT_EQ_STR("D:062cm L:000%  ", line2);
    return 0;
}

static int test_sensors_and_actuators_baseline_bounds(void) {
    SensorData_t data;
    SystemOutputs_t out;

    sensors_init_sample(&data);
    ASSERT_FALSE(data.distance_valid);
    ASSERT_EQ_INT(0, data.distance_cm);

    sensors_update_baseline(&data, 65U, true, 5000U, 200U);
    ASSERT_TRUE(data.distance_valid);
    ASSERT_EQ_INT(65, data.distance_cm);
    ASSERT_EQ_INT(4095, data.lux_adc);
    ASSERT_EQ_INT(200, data.timestamp_ms);

    actuators_init_outputs(&out);
    ASSERT_TRUE(out.green_led);
    ASSERT_FALSE(out.red_led);
    ASSERT_EQ_INT(100, actuators_clamp_pwm_pct(150U));
    ASSERT_EQ_INT(42, actuators_clamp_pwm_pct(42U));
    return 0;
}

static int test_telemetry_formats_fsm_transition_events_and_suppresses_same_state(void) {
    char buf[96];
    FsmEvent_t evt;

    evt.from_state = STATE_IDLE;
    evt.to_state = STATE_WORK_FOCUS;
    evt.cause = FSM_CAUSE_SHORT_PRESS_START;
    ASSERT_TRUE(telemetry_format_fsm_event(buf, sizeof(buf), &evt) > 0);
    ASSERT_EQ_STR("[EVT] FSM: IDLE -> WORK_FOCUS (SHORT_PRESS_START)", buf);

    /* Both wake paths format distinct causes for the exact same state pair */
    evt.from_state = STATE_LOW_POWER_SLEEP;
    evt.to_state = STATE_IDLE;
    evt.cause = FSM_CAUSE_PROXIMITY_WAKE;
    ASSERT_TRUE(telemetry_format_fsm_event(buf, sizeof(buf), &evt) > 0);
    ASSERT_EQ_STR("[EVT] FSM: LOW_POWER_SLEEP -> IDLE (PROXIMITY_WAKE)", buf);

    evt.cause = FSM_CAUSE_BUTTON_WAKE;
    ASSERT_TRUE(telemetry_format_fsm_event(buf, sizeof(buf), &evt) > 0);
    ASSERT_EQ_STR("[EVT] FSM: LOW_POWER_SLEEP -> IDLE (BUTTON_WAKE)", buf);

    /* Same-state button actions keep cause for LCD refresh, but emit no X -> X line */
    evt.from_state = STATE_IDLE;
    evt.to_state = STATE_IDLE;
    evt.cause = FSM_CAUSE_LONG_HOLD_RESET;
    buf[0] = 'x';
    ASSERT_EQ_INT(0, telemetry_format_fsm_event(buf, sizeof(buf), &evt));
    ASSERT_EQ_STR("", buf);

    evt.from_state = STATE_POSTURE_WARNING;
    evt.to_state = STATE_POSTURE_WARNING;
    evt.cause = FSM_CAUSE_SHORT_PRESS_PAUSE;
    buf[0] = 'x';
    ASSERT_EQ_INT(0, telemetry_format_fsm_event(buf, sizeof(buf), &evt));
    ASSERT_EQ_STR("", buf);

    /* FSM_CAUSE_NONE emits nothing; invalid arguments return -1 */
    evt.from_state = STATE_IDLE;
    evt.to_state = STATE_WORK_FOCUS;
    evt.cause = FSM_CAUSE_NONE;
    ASSERT_EQ_INT(0, telemetry_format_fsm_event(buf, sizeof(buf), &evt));
    ASSERT_EQ_STR("", buf);

    ASSERT_EQ_INT(-1, telemetry_format_fsm_event(NULL, sizeof(buf), &evt));
    ASSERT_EQ_INT(-1, telemetry_format_fsm_event(buf, 0U, &evt));
    ASSERT_EQ_INT(-1, telemetry_format_fsm_event(buf, sizeof(buf), NULL));
    return 0;
}

int main(void) {
    printf("Running baseline host tests:\n");
    RUN_TEST(test_fsm_initializes_to_idle_with_liveness_outputs);
    RUN_TEST(test_telemetry_formats_idle_uart_heartbeat);
    RUN_TEST(test_telemetry_formats_initial_idle_lcd_lines);
    RUN_TEST(test_sensors_and_actuators_baseline_bounds);
    RUN_TEST(test_telemetry_formats_fsm_transition_events_and_suppresses_same_state);
    TEST_SUMMARY();
}
