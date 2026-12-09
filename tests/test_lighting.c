#include "test_runner.h"
#include "config.h"
#include "types.h"
#include "sensors.h"
#include "actuators.h"
#include "fsm.h"
#include "telemetry.h"

static int test_sensors_lux_5point_moving_average_smooths_and_clamps(void) {
    LuxFilter_t filter;
    sensors_lux_filter_init(&filter);

    ASSERT_EQ_INT(1000, sensors_lux_filter_push(&filter, 1000U));
    ASSERT_EQ_INT(1100, sensors_lux_filter_push(&filter, 1200U));
    ASSERT_EQ_INT(1200, sensors_lux_filter_push(&filter, 1400U));
    ASSERT_EQ_INT(1300, sensors_lux_filter_push(&filter, 1600U));
    /* Window of 5: (1000+1200+1400+1600+1800)/5 = 1400 */
    ASSERT_EQ_INT(1400, sensors_lux_filter_push(&filter, 1800U));
    /* Next sample evicts 1000 and clamps 5000->4095: (1200+1400+1600+1800+4095)/5 = 2019 */
    ASSERT_EQ_INT(2019, sensors_lux_filter_push(&filter, 5000U));
    return 0;
}

static int test_actuators_inverse_brightness_maps_bright_to_0_and_dark_to_100(void) {
    ASSERT_EQ_INT(0, actuators_lux_adc_to_pwm_pct(0U));
    ASSERT_EQ_INT(0, actuators_lux_adc_to_pwm_pct(32U));
    ASSERT_EQ_INT(0, actuators_lux_adc_to_pwm_pct(60U));
    ASSERT_EQ_INT(24, actuators_lux_adc_to_pwm_pct(1001U));
    ASSERT_EQ_INT(50, actuators_lux_adc_to_pwm_pct(2005U));
    ASSERT_EQ_INT(100, actuators_lux_adc_to_pwm_pct(3950U));
    ASSERT_EQ_INT(100, actuators_lux_adc_to_pwm_pct(4095U));
    return 0;
}

static int test_actuators_pwm_deadband_holds_within_2pct_and_reaches_endpoints(void) {
    ASSERT_EQ_INT(50, actuators_apply_pwm_deadband(50U, 52U));
    ASSERT_EQ_INT(50, actuators_apply_pwm_deadband(50U, 48U));
    ASSERT_EQ_INT(53, actuators_apply_pwm_deadband(50U, 53U));
    ASSERT_EQ_INT(47, actuators_apply_pwm_deadband(50U, 47U));
    ASSERT_EQ_INT(0, actuators_apply_pwm_deadband(2U, 0U));
    ASSERT_EQ_INT(100, actuators_apply_pwm_deadband(98U, 100U));
    return 0;
}

static int test_actuators_slew_rate_clamps_steps_to_5pct(void) {
    ASSERT_EQ_INT(5, actuators_slew_limit_pwm(0U, 50U, 5U));
    ASSERT_EQ_INT(10, actuators_slew_limit_pwm(5U, 50U, 5U));
    ASSERT_EQ_INT(48, actuators_slew_limit_pwm(45U, 48U, 5U));
    ASSERT_EQ_INT(45, actuators_slew_limit_pwm(50U, 10U, 5U));
    ASSERT_EQ_INT(10, actuators_slew_limit_pwm(13U, 10U, 5U));
    ASSERT_EQ_INT(100, actuators_slew_limit_pwm(98U, 150U, 5U));
    return 0;
}

static SensorData_t make_lux_sample(uint16_t lux_adc, uint32_t now_ms) {
    SensorData_t s;
    s.distance_cm = 70U;
    s.distance_valid = true;
    s.lux_adc = lux_adc;
    s.timestamp_ms = now_ms;
    return s;
}

static int test_fsm_ramps_lamp_smoothly_across_all_awake_states_and_zeros_in_sleep(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    s = make_lux_sample(3950U, 200U); /* 100% target */

    fsm_step(&ctx, &s, 200U);
    ASSERT_EQ_INT(5, ctx.outputs.lamp_pwm_pct);
    fsm_step(&ctx, &s, 400U);
    ASSERT_EQ_INT(10, ctx.outputs.lamp_pwm_pct);

    ctx.state = STATE_WORK_FOCUS;
    fsm_step(&ctx, &s, 600U);
    ASSERT_EQ_INT(15, ctx.outputs.lamp_pwm_pct);

    ctx.state = STATE_POSTURE_WARNING;
    fsm_step(&ctx, &s, 800U);
    ASSERT_EQ_INT(20, ctx.outputs.lamp_pwm_pct);

    ctx.state = STATE_BREAK_TIME;
    fsm_step(&ctx, &s, 1000U);
    ASSERT_EQ_INT(25, ctx.outputs.lamp_pwm_pct);

    ctx.state = STATE_LOW_POWER_SLEEP;
    s.distance_cm = 150U;
    fsm_step(&ctx, &s, 1200U);
    ASSERT_EQ_INT(20, ctx.outputs.lamp_pwm_pct);
    for (uint32_t t = 1400U; t <= 2000U; t += 200U) {
        fsm_step(&ctx, &s, t);
    }
    ASSERT_EQ_INT(0, ctx.outputs.lamp_pwm_pct);

    /* Waking from sleep re-initializes target so 2% target is not suppressed to 0% */
    ctx.state = STATE_IDLE;
    s = make_lux_sample(138U, 2200U); /* ~2% target */
    fsm_step(&ctx, &s, 2200U);
    ASSERT_EQ_INT(2, ctx.outputs.lamp_pwm_pct);
    return 0;
}

static int test_fsm_deadband_prevents_pwm_oscillation_on_minor_adc_jitter(void) {
    SystemContext_t ctx;
    SensorData_t s;

    fsm_init(&ctx, true);
    s = make_lux_sample(2005U, 0U); /* 50% target */
    for (uint32_t i = 0U; i < 10U; i++) {
        s.timestamp_ms = i * 200U;
        fsm_step(&ctx, &s, s.timestamp_ms);
    }
    ASSERT_EQ_INT(50, ctx.outputs.lamp_pwm_pct);

    /* +/-2% target jitter around 50% (48%..52%, ~1940..2070 ADC) must hold steady at 50% */
    s = make_lux_sample(1940U, 2200U);
    fsm_step(&ctx, &s, 2200U);
    ASSERT_EQ_INT(50, ctx.outputs.lamp_pwm_pct);

    s = make_lux_sample(2070U, 2400U);
    fsm_step(&ctx, &s, 2400U);
    ASSERT_EQ_INT(50, ctx.outputs.lamp_pwm_pct);
    return 0;
}

static int test_telemetry_formats_adaptive_lamp_lcd_and_uart(void) {
    SystemContext_t ctx;
    SensorData_t s;
    char line1[17];
    char line2[17];
    char uart[128];

    fsm_init(&ctx, true);
    s = make_lux_sample(1001U, 0U); /* 24% target */
    for (uint32_t i = 0U; i < 6U; i++) {
        s.timestamp_ms = i * 200U;
        fsm_step(&ctx, &s, s.timestamp_ms);
    }
    ASSERT_EQ_INT(24, ctx.outputs.lamp_pwm_pct);

    ASSERT_EQ_INT(0, telemetry_format_lcd(line1, line2, sizeof(line1), &ctx, &s));
    ASSERT_EQ_STR("D:070cm L:024%  ", line2);

    ASSERT_TRUE(telemetry_format_uart_status(uart, sizeof(uart), 1000U, &ctx, &s) > 0);
    ASSERT_EQ_STR("TICK=1000,STATE=IDLE,DIST=70,LUX_ADC=1001,PWM=24,TMR=25", uart);
    return 0;
}

int main(void) {
    printf("Running adaptive lighting host tests:\n");
    RUN_TEST(test_sensors_lux_5point_moving_average_smooths_and_clamps);
    RUN_TEST(test_actuators_inverse_brightness_maps_bright_to_0_and_dark_to_100);
    RUN_TEST(test_actuators_pwm_deadband_holds_within_2pct_and_reaches_endpoints);
    RUN_TEST(test_actuators_slew_rate_clamps_steps_to_5pct);
    RUN_TEST(test_fsm_ramps_lamp_smoothly_across_all_awake_states_and_zeros_in_sleep);
    RUN_TEST(test_fsm_deadband_prevents_pwm_oscillation_on_minor_adc_jitter);
    RUN_TEST(test_telemetry_formats_adaptive_lamp_lcd_and_uart);
    TEST_SUMMARY();
}
