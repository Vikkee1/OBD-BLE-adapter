#pragma once
/* Minimal, dependency-free xUnit-style harness for host tests. Not
 * ESP-IDF's Unity - avoids vendoring it just for a handful of host-only
 * assertions. Swap in Unity later if the suite grows enough to want its
 * extra features (fixtures, more assertion types, test runners). */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int         tf_pass_count = 0;
static int         tf_fail_count = 0;
static const char *tf_current_test = NULL;

static inline void tf_check(int ok, const char *expr, const char *file, int line)
{
    if (ok) {
        tf_pass_count++;
    } else {
        printf("  FAIL %s (%s:%d) assertion failed: %s\n", tf_current_test, file, line, expr);
        tf_fail_count++;
    }
}

static inline void tf_check_eq(long expected, long actual, const char *expr,
                                const char *file, int line)
{
    if (expected == actual) {
        tf_pass_count++;
    } else {
        printf("  FAIL %s (%s:%d) %s: expected %ld, got %ld\n",
               tf_current_test, file, line, expr, expected, actual);
        tf_fail_count++;
    }
}

static inline void tf_check_mem(const uint8_t *expected, const uint8_t *actual,
                                 int len, const char *file, int line)
{
    if (memcmp(expected, actual, (size_t)len) == 0) {
        tf_pass_count++;
    } else {
        printf("  FAIL %s (%s:%d) byte array mismatch\n", tf_current_test, file, line);
        tf_fail_count++;
    }
}

#define TEST_ASSERT_TRUE(cond)  tf_check((cond), #cond, __FILE__, __LINE__)
#define TEST_ASSERT_FALSE(cond) tf_check(!(cond), "!(" #cond ")", __FILE__, __LINE__)
#define TEST_ASSERT_EQUAL(expected, actual) \
    tf_check_eq((long)(expected), (long)(actual), #actual, __FILE__, __LINE__)
#define TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, len) \
    tf_check_mem((const uint8_t *)(expected), (const uint8_t *)(actual), (len), __FILE__, __LINE__)

#define RUN_TEST(fn) do {                 \
    tf_current_test = #fn;                \
    printf("RUN  %s\n", #fn);             \
    fn();                                 \
} while (0)

static inline int tf_summary(void)
{
    printf("\n%d passed, %d failed\n", tf_pass_count, tf_fail_count);
    return tf_fail_count ? 1 : 0;
}
