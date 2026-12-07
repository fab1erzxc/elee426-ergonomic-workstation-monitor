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
        sched->tasks[i].started = false;
    }
}

int scheduler_add(Scheduler_t *sched, SchedulerTaskFn_t fn, uint32_t period_ms) {
    if ((sched == NULL) || (fn == NULL) ||
        (period_ms == 0U) || (period_ms > (uint32_t)INT32_MAX)) {
        return -1;
    }
    if (sched->task_count >= SCHEDULER_MAX_TASKS) {
        return -1;
    }

    /* Stable insertion sorted ascending by period_ms (RMS priority order). */
    uint8_t insert_at = sched->task_count;
    while ((insert_at > 0U) && (sched->tasks[insert_at - 1U].period_ms > period_ms)) {
        sched->tasks[insert_at] = sched->tasks[insert_at - 1U];
        insert_at--;
    }

    SchedulerTask_t *slot = &sched->tasks[insert_at];
    slot->fn = fn;
    slot->period_ms = period_ms;
    slot->next_run_ms = 0U;
    slot->started = false;
    sched->task_count++;
    return 0;
}

void scheduler_update(Scheduler_t *sched, uint32_t now_ms) {
    if (sched == NULL) {
        return;
    }

    for (uint8_t i = 0U; i < sched->task_count; i++) {
        SchedulerTask_t *task = &sched->tasks[i];
        if (!task->started) {
            task->fn(now_ms);
            task->started = true;
            task->next_run_ms = now_ms + task->period_ms;
            continue;
        }

        if ((int32_t)(now_ms - task->next_run_ms) < 0) {
            continue;
        }

        task->fn(now_ms);

        task->next_run_ms += task->period_ms;
        if ((int32_t)(now_ms - task->next_run_ms) >= 0) {
            /* Missed one or more periods (long stall): keep one execution per
             * update and resync the cadence instead of bursting catch-ups. */
            task->next_run_ms = now_ms + task->period_ms;
        }
    }
}
