#include "scheduler.h"

#include <stddef.h>

void scheduler_init(Scheduler_t *sched) {
    if (sched == NULL) {
        return;
    }
    sched->task_count = 0U;
    for (uint8_t i = 0U; i < SCHEDULER_MAX_TASKS; i++) {
        sched->tasks[i].fn = NULL;
        sched->tasks[i].period_ms = 0U;
        sched->tasks[i].next_run_ms = 0U;
    }
}

int scheduler_add(Scheduler_t *sched, SchedulerTaskFn_t fn, uint32_t period_ms) {
    if ((sched == NULL) || (fn == NULL) || (period_ms == 0U)) {
        return -1;
    }
    if (sched->task_count >= SCHEDULER_MAX_TASKS) {
        return -1;
    }

    SchedulerTask_t *slot = &sched->tasks[sched->task_count];
    slot->fn = fn;
    slot->period_ms = period_ms;
    slot->next_run_ms = 0U; /* First iteration runs on the first update(). */
    sched->task_count++;
    return 0;
}

uint8_t scheduler_update(Scheduler_t *sched, uint32_t now_ms) {
    if (sched == NULL) {
        return 0U;
    }

    uint8_t executed = 0U;
    for (uint8_t i = 0U; i < sched->task_count; i++) {
        SchedulerTask_t *task = &sched->tasks[i];
        if (now_ms < task->next_run_ms) {
            continue;
        }

        task->fn(now_ms);
        executed++;

        task->next_run_ms += task->period_ms;
        if (now_ms >= task->next_run_ms) {
            /* Missed one or more periods (long stall): keep one execution per
             * update and resync the cadence instead of bursting catch-ups. */
            task->next_run_ms = now_ms + task->period_ms;
        }
    }
    return executed;
}
