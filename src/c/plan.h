#pragma once

/*
 * Standard C headers only, no <pebble.h>: tests/c/ compiles plan.c with the
 * host compiler. pebble.h includes the same headers on the watch.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

/**
 * Most alarms in one plan; wakeup slot 8 is for the refresh (docs/protocol.md).
 */
#define PLAN_MAX_ALARMS 7

/**
 * Title buffer size: 48 bytes of UTF-8 plus the terminator.
 */
#define PLAN_TITLE_SIZE 49

/**
 * Wakeup cookie of the refresh wakeup. Alarm wakeups use the alarm index
 * (0 to PLAN_MAX_ALARMS - 1) as their cookie.
 */
#define PLAN_REFRESH_COOKIE 100

/**
 * Delay of the fallback refresh wakeup that a refresh launch schedules before
 * it syncs, so that a failed sync still leaves a future refresh.
 */
#define PLAN_FALLBACK_REFRESH_DELAY_S (20 * 60)

/**
 * Wakeup API window: no two wakeups within this many seconds of each other.
 */
#define PLAN_WAKEUP_WINDOW_S 60

/**
 * One alarm of the plan. Times are unix seconds (UTC).
 */
typedef struct {
  int32_t alarm_time;
  int32_t meeting_start;
  char title[PLAN_TITLE_SIZE];
} Alarm;

/**
 * The alarm plan the phone sends: alarms in alarm-time order plus the time
 * of the refresh wakeup.
 */
typedef struct {
  uint8_t count;
  Alarm alarms[PLAN_MAX_ALARMS];
  int32_t refresh_time;
} Plan;

/**
 * Tells whether a received plan is complete.
 *
 * @param received_mask Bit i is set when the message for alarm index i arrived.
 * @param count The ALARM_COUNT of the SYNC_DONE message.
 * @return true when count is in range and indexes 0 to count - 1 all arrived.
 */
bool plan_is_complete(uint32_t received_mask, int32_t count);

/**
 * Finds the alarm that a wakeup cookie points at.
 *
 * @param plan The stored plan.
 * @param cookie The wakeup cookie (the alarm index).
 * @return The alarm, or NULL when the cookie is not an alarm index of this plan.
 */
const Alarm *plan_alarm_for_cookie(const Plan *plan, int32_t cookie);

/**
 * Picks the time of the fallback refresh wakeup: now + 20 min, moved forward
 * until it is at least PLAN_WAKEUP_WINDOW_S from every alarm of the plan
 * (the stored alarms still hold their wakeups).
 *
 * @param plan The stored plan; alarms in alarm-time order, at least 60 s apart.
 * @param now The current time (unix seconds).
 * @return The fallback refresh time (unix seconds).
 */
time_t plan_fallback_refresh_time(const Plan *plan, time_t now);
