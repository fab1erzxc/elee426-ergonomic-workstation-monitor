#include "fsm.h"
#include "actuators.h"
#include "config.h"
#include <stddef.h>

DistanceZone_t fsm_classify_distance(uint16_t distance_cm, bool distance_valid) {
    if (!distance_valid || distance_cm > DIST_HYSTERESIS_MAX_CM) {
        return ZONE_AWAY;
    }
    if (distance_cm < DIST_NORMAL_MIN_CM) {
        return ZONE_TOO_CLOSE;
    }
    if (distance_cm <= DIST_NORMAL_MAX_CM) {
        return ZONE_NORMAL;
    }
    return ZONE_HYSTERESIS;
}

static uint32_t default_work_duration(bool demo_mode) {
    return demo_mode ? WORK_DURATION_DEMO_SEC : WORK_DURATION_NORMAL_SEC;
}

static uint32_t posture_grace_ms(bool demo_mode) {
    return demo_mode ? POSTURE_GRACE_DEMO_MS : POSTURE_GRACE_NORMAL_MS;
}

static void apply_awake_normal_outputs(SystemOutputs_t *out) {
    out->green_led = true;
    out->red_led = false;
    out->buzzer_active = false;
    out->lcd_backlight = true;
}

static void apply_posture_warning_outputs(SystemOutputs_t *out, uint32_t alert_elapsed_ms) {
    out->green_led = false;
    out->red_led = true;
    out->buzzer_active = actuators_posture_double_beep_active(alert_elapsed_ms);
    out->lcd_backlight = true;
}

static void update_adaptive_lamp(SystemContext_t *ctx, const SensorData_t *sensors) {
    if (ctx->state == STATE_LOW_POWER_SLEEP) {
        ctx->lamp_target_init = false;
        ctx->lamp_target_pct = 0U;
        ctx->outputs.lamp_pwm_pct = 0U;
        return;
    }
    if (sensors == NULL) {
        return;
    }

    uint8_t raw_target = actuators_lux_adc_to_pwm_pct(sensors->lux_adc);
    if (!ctx->lamp_target_init) {
        ctx->lamp_target_pct = raw_target;
        ctx->lamp_target_init = true;
    } else {
        ctx->lamp_target_pct = actuators_apply_pwm_deadband(ctx->lamp_target_pct, raw_target);
    }

    ctx->outputs.lamp_pwm_pct = actuators_slew_limit_pwm(ctx->outputs.lamp_pwm_pct,
                                                         ctx->lamp_target_pct,
                                                         LAMP_SLEW_STEP_PCT);
}

void fsm_init(SystemContext_t *ctx, bool demo_mode) {
    if (ctx == NULL) {
        return;
    }

    ctx->state = STATE_IDLE;
    ctx->prev_state = STATE_IDLE;
    ctx->demo_mode = demo_mode;
    ctx->timer_remaining_sec = default_work_duration(demo_mode);
    ctx->posture_bad_active = false;
    ctx->posture_bad_start_ms = 0U;
    ctx->posture_alert_start_ms = 0U;
    ctx->away_active = false;
    ctx->away_start_ms = 0U;
    ctx->lamp_target_init = false;
    ctx->lamp_target_pct = 0U;
    actuators_init_outputs(&ctx->outputs);
}

void fsm_step(SystemContext_t *ctx, const SensorData_t *sensors, uint32_t now_ms) {
    if (ctx == NULL) {
        return;
    }

    DistanceZone_t zone = (sensors != NULL)
        ? fsm_classify_distance(sensors->distance_cm, sensors->distance_valid)
        : ZONE_AWAY;

    if (zone == ZONE_NORMAL || zone == ZONE_HYSTERESIS) {
        ctx->posture_bad_active = false;
        ctx->away_active = false;
    } else if (zone == ZONE_AWAY) {
        ctx->posture_bad_active = false;
        if (ctx->state != STATE_LOW_POWER_SLEEP && !ctx->away_active) {
            ctx->away_active = true;
            ctx->away_start_ms = now_ms;
        }
    } else {
        ctx->away_active = false;
    }

    if (ctx->state == STATE_IDLE || ctx->state == STATE_WORK_FOCUS) {
        apply_awake_normal_outputs(&ctx->outputs);

        if (zone == ZONE_TOO_CLOSE) {
            if (!ctx->posture_bad_active) {
                ctx->posture_bad_active = true;
                ctx->posture_bad_start_ms = now_ms;
            } else if ((uint32_t)(now_ms - ctx->posture_bad_start_ms) >= posture_grace_ms(ctx->demo_mode)) {
                ctx->prev_state = ctx->state;
                ctx->state = STATE_POSTURE_WARNING;
                ctx->posture_bad_active = false;
                ctx->posture_alert_start_ms = now_ms;
                apply_posture_warning_outputs(&ctx->outputs, 0U);
            }
        }
    } else if (ctx->state == STATE_POSTURE_WARNING) {
        if (zone == ZONE_NORMAL || zone == ZONE_HYSTERESIS) {
            ctx->state = (ctx->prev_state == STATE_WORK_FOCUS) ? STATE_WORK_FOCUS : STATE_IDLE;
            apply_awake_normal_outputs(&ctx->outputs);
        } else {
            apply_posture_warning_outputs(&ctx->outputs,
                                          (uint32_t)(now_ms - ctx->posture_alert_start_ms));
        }
    }

    update_adaptive_lamp(ctx, sensors);
}
