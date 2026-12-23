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

static void clear_indicators(SystemOutputs_t *out, bool lcd_backlight) {
    out->green_led = false;
    out->red_led = false;
    out->buzzer_active = false;
    out->lcd_backlight = lcd_backlight;
}

static void apply_sleep_outputs(SystemOutputs_t *out) {
    clear_indicators(out, false);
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
    pomodoro_cancel_break(&ctx->pomodoro);
    apply_awake_normal_outputs(&ctx->outputs);
}

static void enter_low_power_sleep(SystemContext_t *ctx, uint32_t now_ms) {
    pomodoro_pause(&ctx->pomodoro, now_ms);
    ctx->state = STATE_LOW_POWER_SLEEP;
    ctx->prev_state = STATE_IDLE;
    ctx->posture_bad_active = false;
    ctx->away_active = false;
    ctx->chime_active = false;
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
        ctx->outputs.lamp_pwm_pct = actuators_slew_limit_pwm(ctx->outputs.lamp_pwm_pct,
                                                             0U,
                                                             LAMP_SLEW_STEP_PCT);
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
    pomodoro_init(&ctx->pomodoro, demo_mode);
    ctx->posture_bad_active = false;
    ctx->posture_bad_start_ms = 0U;
    ctx->posture_alert_start_ms = 0U;
    ctx->away_active = false;
    ctx->away_start_ms = 0U;
    ctx->lamp_target_init = false;
    ctx->lamp_target_pct = 0U;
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

static FsmEvent_t make_fsm_event(SystemState_t from_state,
                                 SystemState_t to_state,
                                 FsmCause_t cause) {
    FsmEvent_t evt;
    evt.from_state = from_state;
    evt.to_state = to_state;
    evt.cause = cause;
    return evt;
}

static FsmCause_t toggle_work_state(SystemContext_t *ctx,
                                    SystemState_t *state_slot,
                                    uint32_t now_ms) {
    if (*state_slot == STATE_WORK_FOCUS) {
        pomodoro_pause(&ctx->pomodoro, now_ms);
        *state_slot = STATE_IDLE;
        return FSM_CAUSE_SHORT_PRESS_PAUSE;
    }
    pomodoro_start_work(&ctx->pomodoro, now_ms);
    *state_slot = STATE_WORK_FOCUS;
    return FSM_CAUSE_SHORT_PRESS_START;
}

FsmEvent_t fsm_handle_button(SystemContext_t *ctx, ButtonEvent_t event, uint32_t now_ms) {
    if (ctx == NULL) {
        return make_fsm_event(STATE_IDLE, STATE_IDLE, FSM_CAUSE_NONE);
    }

    SystemState_t from_state = ctx->state;
    if (event == BTN_EVENT_NONE) {
        return make_fsm_event(from_state, from_state, FSM_CAUSE_NONE);
    }

    if (ctx->state == STATE_LOW_POWER_SLEEP) {
        wake_to_idle(ctx);
        return make_fsm_event(from_state, ctx->state, FSM_CAUSE_BUTTON_WAKE);
    }

    if (event == BTN_EVENT_LONG_HOLD) {
        wake_to_idle(ctx);
        pomodoro_reset(&ctx->pomodoro);
        trigger_chime(ctx, now_ms);
        return make_fsm_event(from_state, ctx->state, FSM_CAUSE_LONG_HOLD_RESET);
    }

    /* BTN_EVENT_SHORT_PRESS */
    FsmCause_t cause = FSM_CAUSE_NONE;
    if (ctx->state == STATE_IDLE || ctx->state == STATE_WORK_FOCUS) {
        cause = toggle_work_state(ctx, &ctx->state, now_ms);
    } else if (ctx->state == STATE_POSTURE_WARNING) {
        cause = toggle_work_state(ctx, &ctx->prev_state, now_ms);
    }
    return make_fsm_event(from_state, ctx->state, cause);
}

bool fsm_set_demo_mode(SystemContext_t *ctx, bool demo_mode) {
    if (ctx == NULL) {
        return false;
    }

    return pomodoro_set_demo_mode(&ctx->pomodoro, demo_mode);
}

static void enter_break_time(SystemContext_t *ctx, uint32_t now_ms) {
    ctx->state = STATE_BREAK_TIME;
    ctx->prev_state = STATE_IDLE;
    ctx->posture_bad_active = false;
    pomodoro_start_break(&ctx->pomodoro, now_ms);
    ctx->break_start_ms = now_ms;
    apply_break_outputs(&ctx->outputs, 0U);
    trigger_chime(ctx, now_ms);
}

static void enter_idle_from_break(SystemContext_t *ctx, uint32_t now_ms) {
    ctx->state = STATE_IDLE;
    ctx->prev_state = STATE_IDLE;
    pomodoro_reset(&ctx->pomodoro);
    apply_awake_normal_outputs(&ctx->outputs);
    trigger_chime(ctx, now_ms);
}

FsmEvent_t fsm_step(SystemContext_t *ctx, const SensorData_t *sensors, uint32_t now_ms) {
    if (ctx == NULL) {
        return make_fsm_event(STATE_IDLE, STATE_IDLE, FSM_CAUSE_NONE);
    }

    SystemState_t from_state = ctx->state;
    FsmCause_t cause = FSM_CAUSE_NONE;

    if (ctx->state == STATE_LOW_POWER_SLEEP) {
        if (!is_proximity_wakeup(sensors)) {
            ctx->away_active = false;
            ctx->posture_bad_active = false;
            apply_sleep_outputs(&ctx->outputs);
            update_adaptive_lamp(ctx, sensors);
            return make_fsm_event(from_state, ctx->state, FSM_CAUSE_NONE);
        }
        wake_to_idle(ctx);
        cause = FSM_CAUSE_PROXIMITY_WAKE;
    }

    PomodoroEvent_t pomo_evt = pomodoro_tick(&ctx->pomodoro, now_ms);
    if (pomo_evt == POMODORO_EVT_WORK_COMPLETED) {
        enter_break_time(ctx, now_ms);
        cause = FSM_CAUSE_WORK_COMPLETED;
    } else if (pomo_evt == POMODORO_EVT_BREAK_COMPLETED) {
        enter_idle_from_break(ctx, now_ms);
        cause = FSM_CAUSE_BREAK_COMPLETED;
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
        } else if (cause == FSM_CAUSE_NONE &&
                   (uint32_t)(now_ms - ctx->away_start_ms) >= away_timeout_ms(pomodoro_is_demo_mode(&ctx->pomodoro))) {
            enter_low_power_sleep(ctx, now_ms);
            cause = FSM_CAUSE_AWAY_TIMEOUT;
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
            } else if ((uint32_t)(now_ms - ctx->posture_bad_start_ms) >= posture_grace_ms(pomodoro_is_demo_mode(&ctx->pomodoro))) {
                ctx->prev_state = ctx->state;
                ctx->state = STATE_POSTURE_WARNING;
                ctx->posture_bad_active = false;
                ctx->posture_alert_start_ms = now_ms;
                apply_posture_warning_outputs(&ctx->outputs, 0U);
                cause = FSM_CAUSE_POSTURE_GRACE_EXPIRED;
            }
        }
    } else if (ctx->state == STATE_POSTURE_WARNING) {
        if (zone == ZONE_NORMAL || zone == ZONE_HYSTERESIS) {
            ctx->state = (ctx->prev_state == STATE_WORK_FOCUS) ? STATE_WORK_FOCUS : STATE_IDLE;
            apply_awake_normal_outputs(&ctx->outputs);
            cause = FSM_CAUSE_POSTURE_RECOVERED;
        } else if (zone == ZONE_AWAY) {
            clear_indicators(&ctx->outputs, true);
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
    return make_fsm_event(from_state, ctx->state, cause);
}
