#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>
#include <stdint.h>

/**
 * Deterministic cooperative scheduler (PRD fallback for preemptive FreeRTOS
 * on the Wokwi Blue Pill emulator, ticket 01): preserves the Rate Monotonic
 * task set (100/200/500 ms) as fixed-period slots driven by millis()/SysTick.
 *
 * Contract (pinned by tests/test_scheduler.c):
 *  - Tasks are stored and executed in Rate Monotonic order (shortest
 *    period_ms first; equal periods preserve registration order).
 *  - On its first update(), each task executes immediately and schedules
 *    next_run_ms = now_ms + period_ms.
 *  - Subsequent executions check signed (int32_t)(now_ms - next_run_ms) >= 0,
 *    making cadence immune to uint32_t millis() wraparound (~49.7 days).
 *  - next_run_ms advances by period_ms to prevent drift; after a long stall it
 *    resyncs to now_ms + period_ms instead of bursting missed iterations.
 */

#define SCHEDULER_MAX_TASKS 8U

typedef void (*SchedulerTaskFn_t)(uint32_t now_ms);

typedef struct {
    SchedulerTaskFn_t fn;       /* Task body; must not block. */
    uint32_t period_ms;         /* Rate Monotonic period (1..INT32_MAX). */
    uint32_t next_run_ms;       /* Next due instant (millis() time base). */
    bool started;               /* True after initial execution. */
} SchedulerTask_t;

typedef struct {
    SchedulerTask_t tasks[SCHEDULER_MAX_TASKS];
    uint8_t task_count;
} Scheduler_t;

#ifdef __cplusplus
extern "C" {
#endif

void scheduler_init(Scheduler_t *sched);

/* Returns 0 on success, -1 on null fn, out-of-range period, or full table. */
int scheduler_add(Scheduler_t *sched, SchedulerTaskFn_t fn, uint32_t period_ms);

/* Runs every due task once in RMS order (shortest period first). */
void scheduler_update(Scheduler_t *sched, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* SCHEDULER_H */
