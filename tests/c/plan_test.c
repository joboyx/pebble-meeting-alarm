/*
 * Host unit tests for the pure plan logic in src/c/plan.c. Built and run by
 * tests/c/Makefile with the system C compiler (no Pebble SDK).
 */
#include <stdio.h>
#include <string.h>

#include "plan.h"

static int s_failures;
static int s_checks;

#define CHECK(cond)                                               \
  do {                                                            \
    s_checks++;                                                   \
    if (!(cond)) {                                                \
      s_failures++;                                               \
      fprintf(stderr, "%s:%d: FAIL %s\n", __FILE__, __LINE__, #cond); \
    }                                                             \
  } while (0)

#define CHECK_TIME(actual, expected)                                         \
  do {                                                                       \
    s_checks++;                                                              \
    const long long got_ = (long long)(actual);                              \
    const long long want_ = (long long)(expected);                           \
    if (got_ != want_) {                                                     \
      s_failures++;                                                          \
      fprintf(stderr, "%s:%d: FAIL %s = %lld, want %lld\n", __FILE__, __LINE__, \
              #actual, got_, want_);                                         \
    }                                                                        \
  } while (0)

// 2026-01-01T00:00:00Z, the same NOW as tests/plan.test.js.
#define NOW 1767225600

/**
 * Builds a plan whose alarms ring at the given times, in the given order.
 */
static Plan plan_with_alarms(const int32_t *alarm_times, uint8_t count) {
  Plan plan;
  memset(&plan, 0, sizeof(plan));
  plan.count = count;
  for (uint8_t i = 0; i < count; i++) {
    plan.alarms[i].alarm_time = alarm_times[i];
    plan.alarms[i].meeting_start = alarm_times[i] + 60;
    snprintf(plan.alarms[i].title, PLAN_TITLE_SIZE, "M%u", (unsigned)(i + 1));
  }
  return plan;
}

static void test_fallback_refresh_time(void) {
  // No alarms: now + 20 min.
  const Plan empty = plan_with_alarms(NULL, 0);
  CHECK_TIME(plan_fallback_refresh_time(&empty, NOW), 1767226800);

  // An alarm exactly 60 s away does not move the refresh.
  const int32_t clear[] = {1767226740, 1767226860};
  const Plan clear_plan = plan_with_alarms(clear, 2);
  CHECK_TIME(plan_fallback_refresh_time(&clear_plan, NOW), 1767226800);

  // An alarm 30 s after now + 20 min: the refresh moves to that alarm + 60 s.
  const int32_t after[] = {1767226830};
  const Plan after_plan = plan_with_alarms(after, 1);
  CHECK_TIME(plan_fallback_refresh_time(&after_plan, NOW), 1767226890);

  // An alarm 30 s before now + 20 min: the refresh still moves forward.
  const int32_t before[] = {1767226770};
  const Plan before_plan = plan_with_alarms(before, 1);
  CHECK_TIME(plan_fallback_refresh_time(&before_plan, NOW), 1767226830);

  // Chained move: the first move lands within 60 s of the next alarm, so the
  // refresh moves again; the third alarm is far enough away.
  const int32_t chained[] = {1767226790, 1767226860, 1767227100};
  const Plan chained_plan = plan_with_alarms(chained, 3);
  CHECK_TIME(plan_fallback_refresh_time(&chained_plan, NOW), 1767226920);
}

static void test_plan_is_complete(void) {
  CHECK(plan_is_complete(0x0, 0));
  CHECK(plan_is_complete(0x7, 3));
  CHECK(!plan_is_complete(0x5, 3));       // index 1 missing
  CHECK(plan_is_complete(0x7f, 7));
  CHECK(!plan_is_complete(0x3f, 7));      // index 6 missing
  CHECK(!plan_is_complete(0xff, 8));      // more alarms than wakeup slots
  CHECK(!plan_is_complete(0x0, -1));
}

static void test_plan_alarm_for_cookie(void) {
  const int32_t times[] = {1767229140, 1767232740};
  const Plan plan = plan_with_alarms(times, 2);

  const Alarm *second = plan_alarm_for_cookie(&plan, 1);
  CHECK(second != NULL);
  if (second) {
    CHECK_TIME(second->alarm_time, 1767232740);
    CHECK(strcmp(second->title, "M2") == 0);
  }
  // A wakeup left from an older plan with more alarms.
  CHECK(plan_alarm_for_cookie(&plan, 2) == NULL);
  CHECK(plan_alarm_for_cookie(&plan, PLAN_REFRESH_COOKIE) == NULL);
}

int main(void) {
  test_fallback_refresh_time();
  test_plan_is_complete();
  test_plan_alarm_for_cookie();
  if (s_failures) {
    fprintf(stderr, "plan_test: %d of %d checks failed\n", s_failures, s_checks);
    return 1;
  }
  printf("plan_test: %d checks passed\n", s_checks);
  return 0;
}
