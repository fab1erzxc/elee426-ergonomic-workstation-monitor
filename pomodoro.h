#ifndef POMODORO_H
#define POMODORO_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    POMODORO_PHASE_WORK = 0,
    POMODORO_PHASE_BREAK
} PomodoroPhase_t;

typedef enum {
    POMODORO_EVT_NONE = 0,
    POMODORO_EVT_WORK_COMPLETED,
    POMODORO_EVT_BREAK_COMPLETED
} PomodoroEvent_t;

typedef struct {
    PomodoroPhase_t phase;
    bool running;
    bool demo_mode;
    uint32_t work_remaining_sec;
    uint32_t break_remaining_sec;
    bool tick_init;
    uint32_t last_tick_ms;
} Pomodoro_t;

/**
 * Initialize Pomodoro_t in the paused WORK phase with the profile's full work duration.
 */
void pomodoro_init(Pomodoro_t *p, bool demo_mode);

/**
 * Start or resume the WORK phase. If phase is not WORK or work_remaining_sec is 0,
 * reloads a full work session before starting so a prior break never leaks into work.
 */
void pomodoro_start_work(Pomodoro_t *p, uint32_t now_ms);

/**
 * Enter the BREAK phase with the active profile's full break duration and
 * prepare the next work counter at full work duration.
 */
void pomodoro_start_break(Pomodoro_t *p, uint32_t now_ms);

/**
 * Settle elapsed whole seconds up to now_ms and pause the active phase.
 */
void pomodoro_pause(Pomodoro_t *p, uint32_t now_ms);

/**
 * Pause any active countdown; if currently in BREAK, discard the interrupted
 * break and reset to paused WORK at full duration so break time never leaks into work.
 */
void pomodoro_cancel_break(Pomodoro_t *p);

/**
 * Reset to paused WORK phase with full profile work and break durations.
 */
void pomodoro_reset(Pomodoro_t *p);

/**
 * Advance the running phase by elapsed whole seconds (preserving sub-second
 * remainder across long ticks). Returns completion event when a phase hits 0.
 */
PomodoroEvent_t pomodoro_tick(Pomodoro_t *p, uint32_t now_ms);

/**
 * Switch between DEMO (true) and NORMAL (false) timing profiles at runtime.
 * Reload rule: when the profile actually changes, reloads both work and break
 * counters to the selected profile's full durations and clears the sub-second
 * tick anchor so the new duration starts cleanly on the next tick.
 * Returns true if the profile changed, false if already in that profile or NULL.
 */
bool pomodoro_set_demo_mode(Pomodoro_t *p, bool demo_mode);

/**
 * Return remaining seconds of the active phase (WORK or BREAK).
 */
uint32_t pomodoro_remaining_sec(const Pomodoro_t *p);

/**
 * Return the current phase (POMODORO_PHASE_WORK or POMODORO_PHASE_BREAK).
 */
PomodoroPhase_t pomodoro_phase(const Pomodoro_t *p);

/**
 * Return true if a work or break countdown is currently running.
 */
bool pomodoro_is_running(const Pomodoro_t *p);

/**
 * Return true if the DEMO profile is active, false for NORMAL.
 */
bool pomodoro_is_demo_mode(const Pomodoro_t *p);

#ifdef __cplusplus
}
#endif

#endif /* POMODORO_H */
