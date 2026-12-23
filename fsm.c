#include "fsm.h"
#include "actuators.h"
#include "config.h"
#include <stddef.h>

static void commit_button_state(ButtonDebouncer_t *btn, bool new_pressed, uint32_t edge_ms) {
    if (new_pressed && !btn->stable_pressed) {
        btn->stable_pressed = true;
        btn->press_start_ms = edge_ms;
        btn->long_fired = false;
    } else if (!new_pressed && btn->stable_pressed) {
        uint32_t hold_ms = (uint32_t)(edge_ms - btn->press_start_ms);
        btn->stable_pressed = false;
        if (!btn->long_fired) {
            if (hold_ms >= BTN_LONG_HOLD_MS) {
                btn->long_queued = true;
            } else {
                btn->short_queued = true;
            }
        }
    }
}

void button_init(ButtonDebouncer_t *btn) {
    if (btn == NULL) {
        return;
    }

    btn->raw_pressed = false;
    btn->stable_pressed = false;
    btn->edge_pending = false;
    btn->long_fired = false;
    btn->short_queued = false;
    btn->long_queued = false;
    btn->last_edge_ms = 0U;
    btn->press_start_ms = 0U;
}

static void settle_pending_edge(ButtonDebouncer_t *btn, uint32_t now_ms) {
    if (btn->edge_pending && (uint32_t)(now_ms - btn->last_edge_ms) >= BTN_DEBOUNCE_MS) {
        commit_button_state(btn, btn->raw_pressed, btn->last_edge_ms);
        btn->edge_pending = false;
    }
}

void button_isr_edge(ButtonDebouncer_t *btn, bool raw_pressed, uint32_t now_ms) {
    if (btn == NULL) {
        return;
    }

    settle_pending_edge(btn, now_ms);

    btn->raw_pressed = raw_pressed;
    btn->last_edge_ms = now_ms;
    btn->edge_pending = (raw_pressed != btn->stable_pressed);
}

ButtonEvent_t button_poll(ButtonDebouncer_t *btn, uint32_t now_ms) {
    if (btn == NULL) {
        return BTN_EVENT_NONE;
    }

    settle_pending_edge(btn, now_ms);

    if (btn->long_queued) {
        btn->long_queued = false;
        return BTN_EVENT_LONG_HOLD;
    }

    if (btn->short_queued) {
        btn->short_queued = false;
        return BTN_EVENT_SHORT_PRESS;
    }

    if (btn->stable_pressed && !btn->edge_pending && !btn->long_fired &&
        (uint32_t)(now_ms - btn->press_start_ms) >= BTN_LONG_HOLD_MS) {
        btn->long_fired = true;
        return BTN_EVENT_LONG_HOLD;
    }

    return BTN_EVENT_NONE;
}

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

static uint32_t default_break_duration(bool demo_mode) {
    return demo_mode ? BREAK_DURATION_DEMO_SEC : BREAK_DURATION_NORMAL_SEC;
}

static uint32_t posture_grace_ms(bool demo_mode) {
    return demo_mode ? POSTURE_GRACE_DEMO_MS : POSTURE_GRACE_NORMAL_MS;
}

static uint32_t away_timeout_ms(bool demo_mode) {
    return demo_mode ? AWAY_TIMEOUT_DEMO_MS : AWAY_TIMEOUT_NORMAL_MS;
}

static void apply_awake_normal_outputs(SystemOutputs_t *out) {
    out->green_led = true;
    out->red_led = false;
    out->buzzer_active = false;
    out->lcd_backlight = true;
}

static void apply_sleep_outputs(SystemOutputs_t *out) {
    out->green_led = false;
    out->red_led = false;
    out->buzzer_active = false;
    out->lcd_backlight = false;
    out->lamp_pwm_pct = 0U;
}

static bool is_proximity_wakeup(const SensorData_t *sensors) {
    return (sensors != NULL && sensors->distance_valid &&
            sensors->distance_cm <= DIST_NORMAL_MAX_CM);
}

static void wake_to_idle(SystemContext_t *ctx) {
    ctx->state = STATE_IDLE;
    ctx->prev_state = STATE_IDLE;
    ctx->posture_bad_active = false;
    ctx->away_active = false;
    ctx->timer_tick_init = false;
    apply_awake_normal_outputs(&ctx->outputs);
}

static void enter_low_power_sleep(SystemContext_t *ctx) {
    if (ctx->state == STATE_BREAK_TIME) {
        ctx->timer_remaining_sec = default_work_duration(ctx->demo_mode);
    }
    ctx->state = STATE_LOW_POWER_SLEEP;
    ctx->prev_state = STATE_IDLE;
    ctx->posture_bad_active = false;
    ctx->away_active = false;
    ctx->timer_tick_init = false;
    ctx->chime_active = false;
    ctx->lamp_target_init = false;
    ctx->lamp_target_pct = 0U;
    apply_sleep_outputs(&ctx->outputs);
}

static void apply_break_outputs(SystemOutputs_t *out, uint32_t break_elapsed_ms) {
    out->green_led = ((break_elapsed_ms % BREAK_BLINK_PERIOD_MS) < BREAK_BLINK_ON_MS);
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
    ctx->timer_tick_init = false;
    ctx->timer_last_tick_ms = 0U;
    ctx->break_start_ms = 0U;
    ctx->chime_active = false;
    ctx->chime_start_ms = 0U;
    actuators_init_outputs(&ctx->outputs);
}

static void trigger_chime(SystemContext_t *ctx, uint32_t now_ms) {
    ctx->chime_active = true;
    ctx->chime_start_ms = now_ms;
    ctx->outputs.buzzer_active = true;
}

static bool is_work_counting(const SystemContext_t *ctx) {
    return (ctx->state == STATE_WORK_FOCUS) ||
           (ctx->state == STATE_POSTURE_WARNING && ctx->prev_state == STATE_WORK_FOCUS);
}

static bool timer_is_counting(const SystemContext_t *ctx) {
    return is_work_counting(ctx) || (ctx->state == STATE_BREAK_TIME);
}

static uint32_t advance_countdown_sec(SystemContext_t *ctx, uint32_t now_ms) {
    if (!timer_is_counting(ctx)) {
        ctx->timer_tick_init = false;
        return ctx->timer_remaining_sec;
    }

    if (!ctx->timer_tick_init) {
        ctx->timer_tick_init = true;
        ctx->timer_last_tick_ms = now_ms;
        return ctx->timer_remaining_sec;
    }

    uint32_t elapsed_ms = (uint32_t)(now_ms - ctx->timer_last_tick_ms);
    uint32_t elapsed_sec = elapsed_ms / 1000U;
    if (elapsed_sec > 0U) {
        ctx->timer_last_tick_ms += elapsed_sec * 1000U;
        if (elapsed_sec >= ctx->timer_remaining_sec) {
            ctx->timer_remaining_sec = 0U;
        } else {
            ctx->timer_remaining_sec -= elapsed_sec;
        }
    }
    return ctx->timer_remaining_sec;
}

static void start_work_state(SystemContext_t *ctx, SystemState_t *target_state, uint32_t now_ms) {
    if (ctx->timer_remaining_sec == 0U) {
        ctx->timer_remaining_sec = default_work_duration(ctx->demo_mode);
    }
    *target_state = STATE_WORK_FOCUS;
    ctx->timer_tick_init = true;
    ctx->timer_last_tick_ms = now_ms;
}

static void pause_work_state(SystemContext_t *ctx, SystemState_t *target_state, uint32_t now_ms) {
    advance_countdown_sec(ctx, now_ms);
    *target_state = STATE_IDLE;
    ctx->timer_tick_init = false;
}

void fsm_handle_button(SystemContext_t *ctx, ButtonEvent_t event, uint32_t now_ms) {
    if (ctx == NULL || event == BTN_EVENT_NONE) {
        return;
    }

    if (ctx->state == STATE_LOW_POWER_SLEEP) {
        wake_to_idle(ctx);
        return;
    }

    if (event == BTN_EVENT_LONG_HOLD) {
        wake_to_idle(ctx);
        ctx->timer_remaining_sec = default_work_duration(ctx->demo_mode);
        trigger_chime(ctx, now_ms);
        return;
    }

    /* BTN_EVENT_SHORT_PRESS */
    if (ctx->state == STATE_IDLE) {
        start_work_state(ctx, &ctx->state, now_ms);
    } else if (ctx->state == STATE_WORK_FOCUS) {
        pause_work_state(ctx, &ctx->state, now_ms);
    } else if (ctx->state == STATE_POSTURE_WARNING) {
        if (ctx->prev_state == STATE_WORK_FOCUS) {
            pause_work_state(ctx, &ctx->prev_state, now_ms);
        } else {
            start_work_state(ctx, &ctx->prev_state, now_ms);
        }
    }
}

void fsm_set_demo_mode(SystemContext_t *ctx, bool demo_mode) {
    if (ctx == NULL) {
        return;
    }

    bool prev_demo = ctx->demo_mode;
    ctx->demo_mode = demo_mode;
    if (ctx->state == STATE_BREAK_TIME) {
        uint32_t max_break = default_break_duration(demo_mode);
        if (ctx->timer_remaining_sec > max_break) {
            ctx->timer_remaining_sec = max_break;
        }
        return;
    }

    uint32_t new_work = default_work_duration(demo_mode);
    if (ctx->state == STATE_IDLE &&
        (ctx->timer_remaining_sec == 0U || ctx->timer_remaining_sec == default_work_duration(prev_demo))) {
        ctx->timer_remaining_sec = new_work;
    } else if (ctx->timer_remaining_sec > new_work) {
        ctx->timer_remaining_sec = new_work;
    }
}

static void enter_break_time(SystemContext_t *ctx, uint32_t now_ms) {
    ctx->state = STATE_BREAK_TIME;
    ctx->prev_state = STATE_IDLE;
    ctx->posture_bad_active = false;
    ctx->timer_remaining_sec = default_break_duration(ctx->demo_mode);
    ctx->timer_tick_init = true;
    ctx->timer_last_tick_ms = now_ms;
    ctx->break_start_ms = now_ms;
    apply_break_outputs(&ctx->outputs, 0U);
    trigger_chime(ctx, now_ms);
}

static void enter_idle_from_break(SystemContext_t *ctx, uint32_t now_ms) {
    ctx->state = STATE_IDLE;
    ctx->prev_state = STATE_IDLE;
    ctx->timer_remaining_sec = default_work_duration(ctx->demo_mode);
    ctx->timer_tick_init = false;
    apply_awake_normal_outputs(&ctx->outputs);
    trigger_chime(ctx, now_ms);
}

void fsm_step(SystemContext_t *ctx, const SensorData_t *sensors, uint32_t now_ms) {
    if (ctx == NULL) {
        return;
    }

    if (ctx->state == STATE_LOW_POWER_SLEEP) {
        if (!is_proximity_wakeup(sensors)) {
            ctx->away_active = false;
            ctx->posture_bad_active = false;
            apply_sleep_outputs(&ctx->outputs);
            update_adaptive_lamp(ctx, sensors);
            return;
        }
        wake_to_idle(ctx);
    }

    uint32_t remaining = advance_countdown_sec(ctx, now_ms);
    if (is_work_counting(ctx) && remaining == 0U) {
        enter_break_time(ctx, now_ms);
    } else if (ctx->state == STATE_BREAK_TIME && remaining == 0U) {
        enter_idle_from_break(ctx, now_ms);
    }

    DistanceZone_t zone = (sensors != NULL)
        ? fsm_classify_distance(sensors->distance_cm, sensors->distance_valid)
        : ZONE_AWAY;

    if (zone == ZONE_NORMAL || zone == ZONE_HYSTERESIS) {
        ctx->posture_bad_active = false;
        ctx->away_active = false;
    } else if (zone == ZONE_AWAY) {
        ctx->posture_bad_active = false;
        if (!ctx->away_active) {
            ctx->away_active = true;
            ctx->away_start_ms = now_ms;
        } else if ((uint32_t)(now_ms - ctx->away_start_ms) >= away_timeout_ms(ctx->demo_mode)) {
            enter_low_power_sleep(ctx);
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
    } else if (ctx->state == STATE_BREAK_TIME) {
        apply_break_outputs(&ctx->outputs, (uint32_t)(now_ms - ctx->break_start_ms));
    }

    if (ctx->chime_active) {
        if ((uint32_t)(now_ms - ctx->chime_start_ms) < CHIME_DURATION_MS) {
            ctx->outputs.buzzer_active = true;
        } else {
            ctx->chime_active = false;
        }
    }

    update_adaptive_lamp(ctx, sensors);
}
