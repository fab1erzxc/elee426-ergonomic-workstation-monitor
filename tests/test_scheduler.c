#include "test_runner.h"
#include "config.h"
#include "scheduler.h"

#define MAX_CALL_HISTORY 64U

typedef struct {
    uint32_t tick_ms;
    uint8_t task_id;
} CallRecord_t;

static CallRecord_t g_calls[MAX_CALL_HISTORY];
static uint8_t g_call_count = 0U;
static uint32_t g_run_counts[3U];

static void reset_recorder(void) {
    g_call_count = 0U;
    for (uint8_t i = 0U; i < 3U; i++) {
        g_run_counts[i] = 0U;
    }
}

static void record_call(uint32_t tick_ms, uint8_t task_id) {
    if (g_call_count < MAX_CALL_HISTORY) {
        g_calls[g_call_count].tick_ms = tick_ms;
        g_calls[g_call_count].task_id = task_id;
        g_call_count++;
    }
    g_run_counts[task_id]++;
}

static void task_0(uint32_t now_ms) { record_call(now_ms, 0U); }
static void task_1(uint32_t now_ms) { record_call(now_ms, 1U); }
static void task_2(uint32_t now_ms) { record_call(now_ms, 2U); }

static uint8_t count_calls_of(uint8_t task_id) {
    return (uint8_t)g_run_counts[task_id];
}

/* RMS order: shortest-period task must execute first even when registered
 * after a slower task. */
static int test_scheduler_enforces_shortest_period_first_rms_order(void) {
    Scheduler_t sched;
    reset_recorder();
    scheduler_init(&sched);
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_2, 500U));
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_0, 100U));
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_1, 200U));

    scheduler_update(&sched, 0U);

    ASSERT_EQ_INT(3, g_call_count);
    ASSERT_EQ_INT(0, g_calls[0].task_id); /* 100 ms first */
    ASSERT_EQ_INT(1, g_calls[1].task_id); /* 200 ms second */
    ASSERT_EQ_INT(2, g_calls[2].task_id); /* 500 ms third */
    return 0;
}

/* A 100 ms task must fire exactly on its period boundaries: 0, 100, 200 ...
 * and never on intermediate updates (50, 150) - no drift, no double-fire. */
static int test_scheduler_100ms_task_fires_only_on_period_boundaries(void) {
    Scheduler_t sched;
    reset_recorder();
    scheduler_init(&sched);
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_0, 100U));

    static const uint32_t updates[] = { 0U, 50U, 99U, 100U, 150U, 200U, 201U };
    for (uint8_t i = 0U; i < (uint8_t)(sizeof(updates) / sizeof(updates[0])); i++) {
        scheduler_update(&sched, updates[i]);
    }

    ASSERT_EQ_INT(3, count_calls_of(0U));
    ASSERT_EQ_INT(0, g_calls[0].tick_ms);
    ASSERT_EQ_INT(100, g_calls[1].tick_ms);
    ASSERT_EQ_INT(200, g_calls[2].tick_ms);
    return 0;
}

/* Full RMS task set of the workstation monitor: 100/200/500 ms must interleave
 * exactly like the Rate Monotonic schedule over two seconds. */
static int test_scheduler_rms_set_interleaves_like_rms_schedule(void) {
    Scheduler_t sched;
    reset_recorder();
    scheduler_init(&sched);
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_0, 100U));
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_1, 200U));
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_2, 500U));

    for (uint32_t now = 0U; now <= 2000U; now += 100U) {
        scheduler_update(&sched, now);
    }

    ASSERT_EQ_INT(21, count_calls_of(0U)); /* 0..2000 step 100 */
    ASSERT_EQ_INT(11, count_calls_of(1U)); /* 0..2000 step 200 */
    ASSERT_EQ_INT(5, count_calls_of(2U));  /* 0,500,1000,1500,2000 */
    return 0;
}

/* vTaskDelayUntil-equivalent catch-up: after one long stall the task runs
 * once and resyncs to now + period instead of bursting missed iterations. */
static int test_scheduler_resyncs_after_long_gap_without_burst(void) {
    Scheduler_t sched;
    reset_recorder();
    scheduler_init(&sched);
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_0, 100U));

    scheduler_update(&sched, 0U);      /* first iteration */
    scheduler_update(&sched, 1000U);   /* long gap: 10 missed periods */

    ASSERT_EQ_INT(2, count_calls_of(0U));
    ASSERT_EQ_INT(1000, g_calls[1].tick_ms);

    /* Next due moment is resynced to 1100, not to 1100..1000 burst backlog. */
    scheduler_update(&sched, 1050U);
    ASSERT_EQ_INT(2, count_calls_of(0U));
    scheduler_update(&sched, 1100U);
    ASSERT_EQ_INT(3, count_calls_of(0U));
    return 0;
}

/* A task must not run twice within one period even if loop() spins fast. */
static int test_scheduler_ignores_updates_between_due_times(void) {
    Scheduler_t sched;
    reset_recorder();
    scheduler_init(&sched);
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_0, 200U));

    for (uint32_t now = 0U; now < 200U; now += 10U) {
        scheduler_update(&sched, now);
    }

    ASSERT_EQ_INT(1, count_calls_of(0U));
    return 0;
}

/* Scheduler handles uint32_t millis() wraparound (~49.7 days) cleanly without
 * stalling or bursting. */
static int test_scheduler_handles_uint32_wraparound_without_burst_or_stall(void) {
    Scheduler_t sched;
    reset_recorder();
    scheduler_init(&sched);
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_0, 100U));

    /* Bootstrap near wraparound: 0 -> fast-forward via resync to 0xFFFFFFA0UL. */
    scheduler_update(&sched, 0U);
    scheduler_update(&sched, 0x70000000UL);
    scheduler_update(&sched, 0xE0000000UL);
    scheduler_update(&sched, 0xFFFFFFA0UL);
    ASSERT_EQ_INT(4, count_calls_of(0U));

    /* Next due instant wraps around UINT32_MAX: 0xFFFFFFA0 + 100 = 0x00000004. */
    scheduler_update(&sched, 0xFFFFFFFEUL);
    ASSERT_EQ_INT(4, count_calls_of(0U));

    scheduler_update(&sched, 0x00000003UL);
    ASSERT_EQ_INT(4, count_calls_of(0U));

    scheduler_update(&sched, 0x00000004UL);
    ASSERT_EQ_INT(5, count_calls_of(0U));

    scheduler_update(&sched, 0x00000067UL);
    ASSERT_EQ_INT(5, count_calls_of(0U));

    scheduler_update(&sched, 0x00000068UL);
    ASSERT_EQ_INT(6, count_calls_of(0U));
    return 0;
}

/* Invalid registrations are loud failures, not silent no-ops; the table
 * fills to SCHEDULER_MAX_TASKS and then refuses further tasks. */
static int test_scheduler_add_rejects_invalid_arguments(void) {
    Scheduler_t sched;
    scheduler_init(&sched);

    ASSERT_EQ_INT(-1, scheduler_add(&sched, (SchedulerTaskFn_t)0, 100U));
    ASSERT_EQ_INT(-1, scheduler_add(&sched, task_0, 0U));
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_0, 100U));
    ASSERT_EQ_INT(0, scheduler_add(&sched, task_1, 200U));
    for (uint8_t i = 0U; i < (SCHEDULER_MAX_TASKS - 2U); i++) {
        ASSERT_EQ_INT(0, scheduler_add(&sched, task_2, 300U + (uint32_t)i));
    }
    ASSERT_EQ_INT(-1, scheduler_add(&sched, task_2, 999U));
    return 0;
}

int main(void) {
    printf("Running scheduler host tests:\n");
    RUN_TEST(test_scheduler_enforces_shortest_period_first_rms_order);
    RUN_TEST(test_scheduler_100ms_task_fires_only_on_period_boundaries);
    RUN_TEST(test_scheduler_rms_set_interleaves_like_rms_schedule);
    RUN_TEST(test_scheduler_resyncs_after_long_gap_without_burst);
    RUN_TEST(test_scheduler_ignores_updates_between_due_times);
    RUN_TEST(test_scheduler_handles_uint32_wraparound_without_burst_or_stall);
    RUN_TEST(test_scheduler_add_rejects_invalid_arguments);
    TEST_SUMMARY();
}
