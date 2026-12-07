#ifndef TEST_RUNNER_H
#define TEST_RUNNER_H

#include <stdio.h>
#include <string.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond) do {                                                \
    if (!(cond)) {                                                            \
        fprintf(stderr, "FAIL %s:%d: expected true: %s\n",                    \
                __FILE__, __LINE__, #cond);                                   \
        return 1;                                                             \
    }                                                                         \
} while (0)

#define ASSERT_FALSE(cond) ASSERT_TRUE(!(cond))

#define ASSERT_EQ_INT(expected, actual) do {                                  \
    long long _exp = (long long)(expected);                                   \
    long long _act = (long long)(actual);                                     \
    if (_exp != _act) {                                                       \
        fprintf(stderr, "FAIL %s:%d: expected %lld, got %lld (%s)\n",         \
                __FILE__, __LINE__, _exp, _act, #actual);                     \
        return 1;                                                             \
    }                                                                         \
} while (0)

#define ASSERT_EQ_STR(expected, actual) do {                                  \
    const char *_exp = (expected);                                            \
    const char *_act = (actual);                                              \
    if (strcmp(_exp, _act) != 0) {                                            \
        fprintf(stderr, "FAIL %s:%d: expected \"%s\", got \"%s\"\n",          \
                __FILE__, __LINE__, _exp, _act);                              \
        return 1;                                                             \
    }                                                                         \
} while (0)

#define RUN_TEST(fn) do {                                                     \
    g_tests_run++;                                                            \
    if ((fn)() != 0) {                                                        \
        g_tests_failed++;                                                     \
        fprintf(stderr, "  [FAIL] %s\n", #fn);                                \
    } else {                                                                  \
        printf("  [PASS] %s\n", #fn);                                         \
    }                                                                         \
} while (0)

#define TEST_SUMMARY() do {                                                   \
    printf("Tests run: %d, Failed: %d\n", g_tests_run, g_tests_failed);       \
    return (g_tests_failed == 0) ? 0 : 1;                                     \
} while (0)

#endif /* TEST_RUNNER_H */
