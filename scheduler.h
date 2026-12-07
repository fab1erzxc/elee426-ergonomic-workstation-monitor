#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>

/**
 * Deterministic cooperative scheduler (PRD fallback for preemptive FreeRTOS
 * on the Wokwi Blue Pill emulator, ticket 01): preserves the Rate Monotonic
 * task set (100/200/500 ms) as fixed-period slots driven by millis()/SysTick.
 *
 * Contract (pinned by tests/test_scheduler.c):
 *  - Tasks execute in REGISTRATION order; callers register shortest period
 *    first so the runtime order matches the Rate Monotonic priority order.
 *  - A task runs once per update() call at its due instant: now >= next_run.
 *  - next_run advances by the period, so the cadence never drifts.
 *  - After a long stall the task runs once and resyncs (next_run = now +
 *    period) instead of bursting missed iterations.
 */

#define SCHEDULER_MAX_TASKS 8U

typedef void (*SchedulerTaskFn_t)(uint32_t now_ms);

typedef struct {
    SchedulerTaskFn_t fn;       /* Task body; must not block. */
    uint32_t period_ms;         /* Rate Monotonic period. */
    uint32_t next_run_ms;       /* Next due instant (millis() time base). */
} SchedulerTask_t;

typedef struct {
    SchedulerTask_t tasks[SCHEDULER_MAX_TASKS];
    uint8_t task_count;
} Scheduler_t;

#ifdef __cplusplus
extern "C" {
#endif

void scheduler_init(Scheduler_t *sched);

/* Returns 0 on success, -1 on null fn, zero period, or full table. */
int scheduler_add(Scheduler_t *sched, SchedulerTaskFn_t fn, uint32_t period_ms);

/* Runs every due task once (in registration order) and returns how many
 * task bodies executed. */
uint8_t scheduler_update(Scheduler_t *sched, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* SCHEDULER_H */
