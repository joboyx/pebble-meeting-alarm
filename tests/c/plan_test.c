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
  // No alarms: now + 20 min (1767226800).
  const Plan empty = plan_with_alarms(NULL, 0);
  CHECK_TIME(plan_fallback_refresh_time(&empty, NOW, 0), 1767226800);

  // An alarm 120 s before (its start 60 s before) and one 60 s after do not
  // move the refresh.
  const int32_t clear[] = {1767226680, 1767226860};
  const Plan clear_plan = plan_with_alarms(clear, 2);
  CHECK_TIME(plan_fallback_refresh_time(&clear_plan, NOW, 0), 1767226800);

  // An alarm 30 s after now + 20 min: the refresh moves to that alarm + 60 s,
  // which is the meeting start, so it moves 60 s past the start.
  const int32_t after[] = {1767226830};
  const Plan after_plan = plan_with_alarms(after, 1);
  CHECK_TIME(plan_fallback_refresh_time(&after_plan, NOW, 0), 1767226950);

  // A meeting that starts 30 s before now + 20 min: a snooze rings then, so
  // the refresh moves to the start + 60 s.
  const int32_t start_before[] = {1767226710};
  const Plan start_before_plan = plan_with_alarms(start_before, 1);
  CHECK_TIME(plan_fallback_refresh_time(&start_before_plan, NOW, 0), 1767226830);

  // A pending snooze 30 s after now + 20 min moves the refresh past it.
  CHECK_TIME(plan_fallback_refresh_time(&empty, NOW, 1767226830), 1767226890);
}

static void test_clear_refresh_time(void) {
  // Chained moves: past the first alarm and its start, then past a snooze
  // that the moved refresh now hits.
  const int32_t alarms[] = {1767229170};
  const Plan plan = plan_with_alarms(alarms, 1);
  CHECK_TIME(plan_clear_refresh_time(&plan, 1767229200, 1767229320), 1767229380);
  // A refresh clear of everything stays.
  CHECK_TIME(plan_clear_refresh_time(&plan, 1767232800, 1767229320), 1767232800);
}

static void test_plan_is_complete(void) {
  CHECK(plan_is_complete(0x0, 0));
  CHECK(plan_is_complete(0x7, 3));
  CHECK(!plan_is_complete(0x5, 3));       // index 1 missing
  CHECK(plan_is_complete(0x3f, 6));
  CHECK(!plan_is_complete(0x1f, 6));      // index 5 missing
  CHECK(!plan_is_complete(0x7f, 7));      // 7 alarms leave no wakeup for the snooze
  CHECK(!plan_is_complete(0x0, -1));
}

static void test_snooze_time(void) {
  // Lead 60 s: the snooze rings at the meeting start.
  const Alarm lead = {.alarm_time = 1767229140, .meeting_start = 1767229200};
  CHECK_TIME(plan_snooze_time(&lead, 1767229145), 1767229200);
  // The meeting starts in 30 s or less: no snooze, Up dismisses.
  CHECK_TIME(plan_snooze_time(&lead, 1767229170), 0);
  // Lead 0, or an alarm that is a snooze already: it rings at the start.
  const Alarm at_start = {.alarm_time = 1767229200, .meeting_start = 1767229200};
  CHECK_TIME(plan_snooze_time(&at_start, 1767229140), 0);
}

static void test_snooze_offered(void) {
  // A test alarm at 1767229140 snoozes to its start 60 s later.
  // 31 s before the start: the zz shows and Up snoozes.
  CHECK(plan_snooze_offered(1767229200, 1767229169));
  // 30 s before the start, or later: no zz, Up dismisses.
  CHECK(!plan_snooze_offered(1767229200, 1767229170));
  CHECK(!plan_snooze_offered(1767229200, 1767229200));
  // No snooze time (snooze off, lead 0, a snooze ring).
  CHECK(!plan_snooze_offered(0, 1767229140));
  // The screen and the check agree at the same moment.
  const Plan empty = plan_with_alarms(NULL, 0);
  CHECK(plan_snooze_check(&empty, 1767229200, 0, 1767229169) == PLAN_SNOOZE_OK);
  CHECK(plan_snooze_check(&empty, 1767229200, 0, 1767229170) == PLAN_SNOOZE_NONE);
}

static void test_snooze_check(void) {
  // Alarms at 9:59 and 10:00 UTC+0 (1767261540, 1767261600); now is 9:59:05.
  const int32_t times[] = {1767261540, 1767261600};
  Plan plan = plan_with_alarms(times, 2);
  plan.refresh_time = 1767265200;
  const time_t now = 1767261545;

  // Snoozing the 9:59 alarm to 10:00 hits the pending 10:00 alarm.
  CHECK(plan_snooze_check(&plan, 1767261600, 0, now) == PLAN_SNOOZE_REFUSED);
  // 60 s from every pending wakeup is clear; the 9:59 alarm already rang.
  CHECK(plan_snooze_check(&plan, 1767261660, 0, now) == PLAN_SNOOZE_OK);
  // Within 60 s of the refresh.
  CHECK(plan_snooze_check(&plan, 1767265170, 0, now) == PLAN_SNOOZE_REFUSED);
  // No snooze time, or one within 30 s of now: Up dismisses.
  CHECK(plan_snooze_check(&plan, 0, 0, now) == PLAN_SNOOZE_NONE);
  CHECK(plan_snooze_check(&plan, now + 30, 0, now) == PLAN_SNOOZE_NONE);
}

static void test_snooze_check_pending_snooze(void) {
  // No plan alarms; the refresh is far ahead. Now is 10:00:00 UTC+0.
  Plan plan = plan_with_alarms(NULL, 0);
  plan.refresh_time = 1767265200;
  const time_t now = 1767261600;

  // A snooze of an earlier alarm rings at 10:30: a second snooze to 10:15,
  // far from every wakeup, would overwrite the one stored snooze.
  CHECK(plan_snooze_check(&plan, 1767262500, 1767263400, now) == PLAN_SNOOZE_REFUSED);
  // The stored snooze rang at 9:59 (at or before now): its wakeup is gone.
  CHECK(plan_snooze_check(&plan, 1767262500, 1767261540, now) == PLAN_SNOOZE_OK);
  CHECK(plan_snooze_check(&plan, 1767262500, 1767261600, now) == PLAN_SNOOZE_OK);
  // A pending snooze does not turn "no snooze possible" into a refusal.
  CHECK(plan_snooze_check(&plan, 0, 1767263400, now) == PLAN_SNOOZE_NONE);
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

static void test_must_hold(void) {
  // One alarm at 9:59:00 UTC+0 (1767261540).
  const int32_t times[] = {1767261540};
  const Plan plan = plan_with_alarms(times, 1);

  // 36 s before: the plan can still be replaced. From 35 s before until it
  // rings: hold. After it rang: replace.
  CHECK(!plan_must_hold(&plan, 0, 1767261504));
  CHECK(plan_must_hold(&plan, 0, 1767261505));
  CHECK(plan_must_hold(&plan, 0, 1767261540));
  CHECK(!plan_must_hold(&plan, 0, 1767261541));

  // A snooze to 10:00:00 holds the plan in the same way.
  CHECK(!plan_must_hold(&plan, 1767261600, 1767261564));
  CHECK(plan_must_hold(&plan, 1767261600, 1767261565));

  // Nothing planned, no snooze.
  const Plan empty = plan_with_alarms(NULL, 0);
  CHECK(!plan_must_hold(&empty, 0, NOW));
}

static void test_repeat(void) {
  RungLog log;
  memset(&log, 0, sizeof(log));
  const Alarm at_start = {.alarm_time = 1767261600, .meeting_start = 1767261600};
  const Alarm before = {.alarm_time = 1767261540, .meeting_start = 1767261600};
  // The meeting never rang: a late alarm at its start rings.
  CHECK(!plan_is_repeat(&log, &at_start));

  plan_rung_add(&log, 1767261600);
  CHECK(plan_is_repeat(&log, &at_start));
  // An alarm before the start is a new one (for example a shorter lead time).
  CHECK(!plan_is_repeat(&log, &before));
  // Another meeting.
  const Alarm other = {.alarm_time = 1767262200, .meeting_start = 1767262200};
  CHECK(!plan_is_repeat(&log, &other));

  // The log keeps the newest 6: five more rings keep it, a sixth drops it.
  for (int32_t i = 1; i <= 5; i++) {
    plan_rung_add(&log, 1767261600 + i * 600);
  }
  CHECK(plan_is_repeat(&log, &at_start));
  plan_rung_add(&log, 1767265200);
  CHECK(!plan_is_repeat(&log, &at_start));
  CHECK(plan_is_repeat(&log, &other));
}

static void test_end_reminder(void) {
  RungLog log;
  memset(&log, 0, sizeof(log));
  // Two back-to-back meetings: the first ends at 1767240000, where the second starts.
  Plan plan;
  memset(&plan, 0, sizeof(plan));
  plan.count = 2;
  plan.refresh_time = 1767250000;
  plan.alarms[0] = (Alarm){.alarm_time = 1767240000, .meeting_start = 1767240000};
  plan.alarms[1] = (Alarm){.alarm_time = 1767240000, .meeting_start = 1767240000, .is_end = true};
  const Alarm *start = &plan.alarms[0];
  const Alarm *end = &plan.alarms[1];

  // The start alarm rings, so the end reminder is left out.
  CHECK(plan_end_is_covered(&plan, &log, 0, end));
  CHECK(!plan_end_is_covered(&plan, &log, 0, start));
  // The meeting already rang (5 min lead): its late alarm is silent, the end reminder stays.
  plan_rung_add(&log, 1767240000);
  CHECK(plan_is_repeat(&log, start));
  CHECK(!plan_is_repeat(&log, end));
  CHECK(!plan_end_is_covered(&plan, &log, 0, end));
  // A snooze to that start takes its place.
  CHECK(plan_end_is_covered(&plan, &log, 1767240000, end));
  CHECK(plan_end_is_covered(&plan, &log, 1767240060, end));
  CHECK(!plan_end_is_covered(&plan, &log, 1767240061, end));
}

static void test_end_reminder_and_snooze(void) {
  Plan plan;
  memset(&plan, 0, sizeof(plan));
  plan.count = 1;
  plan.refresh_time = 1767250000;
  plan.alarms[0] = (Alarm){.alarm_time = 1767240000, .meeting_start = 1767240000, .is_end = true};

  // The end reminder does not refuse the snooze; it gives way.
  CHECK(plan_snooze_check(&plan, 1767240000, 0, 1767239700) == PLAN_SNOOZE_OK);
  CHECK(plan_end_blocks_snooze(&plan, 1767240000, 1767239700));
  CHECK(plan_end_blocks_snooze(&plan, 1767240059, 1767239700));
  CHECK(!plan_end_blocks_snooze(&plan, 1767240060, 1767239700));
  // A start alarm at that time still refuses it, and is never moved.
  plan.alarms[0].is_end = false;
  CHECK(plan_snooze_check(&plan, 1767240000, 0, 1767239700) == PLAN_SNOOZE_REFUSED);
  CHECK(!plan_end_blocks_snooze(&plan, 1767240000, 1767239700));
}

int main(void) {
  test_must_hold();
  test_repeat();
  test_end_reminder();
  test_end_reminder_and_snooze();
  test_fallback_refresh_time();
  test_clear_refresh_time();
  test_plan_is_complete();
  test_plan_alarm_for_cookie();
  test_snooze_time();
  test_snooze_offered();
  test_snooze_check();
  test_snooze_check_pending_snooze();
  if (s_failures) {
    fprintf(stderr, "plan_test: %d of %d checks failed\n", s_failures, s_checks);
    return 1;
  }
  printf("plan_test: %d checks passed\n", s_checks);
  return 0;
}
