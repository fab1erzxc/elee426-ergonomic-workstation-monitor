#include "pomodoro.h"
#include "config.h"
#include <stddef.h>

static uint32_t default_work_duration(bool demo_mode) {
    return demo_mode ? WORK_DURATION_DEMO_SEC : WORK_DURATION_NORMAL_SEC;
}

static uint32_t default_break_duration(bool demo_mode) {
    return demo_mode ? BREAK_DURATION_DEMO_SEC : BREAK_DURATION_NORMAL_SEC;
}

static uint32_t *active_counter(Pomodoro_t *p) {
    return (p->phase == POMODORO_PHASE_BREAK)
        ? &p->break_remaining_sec
        : &p->work_remaining_sec;
}

void pomodoro_init(Pomodoro_t *p, bool demo_mode) {
    if (p == NULL) {
        return;
    }

    p->demo_mode = demo_mode;
    pomodoro_reset(p);
}

void pomodoro_reset(Pomodoro_t *p) {
    if (p == NULL) {
        return;
    }

    p->phase = POMODORO_PHASE_WORK;
    p->running = false;
    p->work_remaining_sec = default_work_duration(p->demo_mode);
    p->break_remaining_sec = default_break_duration(p->demo_mode);
    p->tick_init = false;
    p->last_tick_ms = 0U;
}

void pomodoro_start_work(Pomodoro_t *p, uint32_t now_ms) {
    if (p == NULL) {
        return;
    }

    if (p->phase != POMODORO_PHASE_WORK || p->work_remaining_sec == 0U) {
        p->phase = POMODORO_PHASE_WORK;
        p->work_remaining_sec = default_work_duration(p->demo_mode);
    }
    p->running = true;
    p->tick_init = true;
    p->last_tick_ms = now_ms;
}

void pomodoro_start_break(Pomodoro_t *p, uint32_t now_ms) {
    if (p == NULL) {
        return;
    }

    p->phase = POMODORO_PHASE_BREAK;
    p->break_remaining_sec = default_break_duration(p->demo_mode);
    p->work_remaining_sec = default_work_duration(p->demo_mode);
    p->running = true;
    p->tick_init = true;
    p->last_tick_ms = now_ms;
}

void pomodoro_pause(Pomodoro_t *p, uint32_t now_ms) {
    if (p == NULL) {
        return;
    }

    if (p->running) {
        (void)pomodoro_tick(p, now_ms);
    }
    p->running = false;
    p->tick_init = false;
}

void pomodoro_cancel_break(Pomodoro_t *p) {
    if (p == NULL) {
        return;
    }

    if (p->phase == POMODORO_PHASE_BREAK) {
        pomodoro_reset(p);
        return;
    }

    p->running = false;
    p->tick_init = false;
}

PomodoroEvent_t pomodoro_tick(Pomodoro_t *p, uint32_t now_ms) {
    if (p == NULL || !p->running) {
        if (p != NULL) {
            p->tick_init = false;
        }
        return POMODORO_EVT_NONE;
    }

    uint32_t *rem = active_counter(p);
    if (!p->tick_init) {
        p->tick_init = true;
        p->last_tick_ms = now_ms;
    } else {
        uint32_t elapsed_ms = (uint32_t)(now_ms - p->last_tick_ms);
        uint32_t elapsed_sec = elapsed_ms / 1000U;
        if (elapsed_sec > 0U) {
            p->last_tick_ms += elapsed_sec * 1000U;
            *rem = (elapsed_sec >= *rem) ? 0U : (*rem - elapsed_sec);
        }
    }

    if (*rem == 0U) {
        p->running = false;
        p->tick_init = false;
        return (p->phase == POMODORO_PHASE_BREAK)
            ? POMODORO_EVT_BREAK_COMPLETED
            : POMODORO_EVT_WORK_COMPLETED;
    }

    return POMODORO_EVT_NONE;
}

bool pomodoro_set_demo_mode(Pomodoro_t *p, bool demo_mode) {
    if (p == NULL || p->demo_mode == demo_mode) {
        return false;
    }

    p->demo_mode = demo_mode;
    p->work_remaining_sec = default_work_duration(demo_mode);
    p->break_remaining_sec = default_break_duration(demo_mode);
    p->tick_init = false;
    return true;
}

uint32_t pomodoro_remaining_sec(const Pomodoro_t *p) {
    if (p == NULL) {
        return 0U;
    }

    return (p->phase == POMODORO_PHASE_BREAK)
        ? p->break_remaining_sec
        : p->work_remaining_sec;
}

PomodoroPhase_t pomodoro_phase(const Pomodoro_t *p) {
    if (p == NULL) {
        return POMODORO_PHASE_WORK;
    }

    return p->phase;
}

bool pomodoro_is_running(const Pomodoro_t *p) {
    if (p == NULL) {
        return false;
    }

    return p->running;
}

bool pomodoro_is_demo_mode(const Pomodoro_t *p) {
    if (p == NULL) {
        return false;
    }

    return p->demo_mode;
}
