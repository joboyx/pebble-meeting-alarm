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
 * Wakeups one app can have scheduled at a time (Wakeup API).
 */
#define PLAN_MAX_WAKEUPS 8

/**
 * Most alarms in one plan: the other 2 wakeups are the snooze and the
 * refresh (docs/protocol.md).
 */
#define PLAN_MAX_ALARMS 6

_Static_assert(PLAN_MAX_ALARMS + 2 <= PLAN_MAX_WAKEUPS,
               "alarms + snooze + refresh must fit the app's wakeups");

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
 * Wakeup cookie of the snooze wakeup.
 */
#define PLAN_SNOOZE_COOKIE 101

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
 * No wakeup is planned within this many seconds of now, so its time cannot
 * pass before it is scheduled (the Wakeup API refuses a time that passed).
 */
#define PLAN_WAKEUP_MIN_DELAY_S 30

/**
 * One alarm of the plan: a start alarm or an end reminder. Times are unix
 * seconds (UTC).
 */
typedef struct {
  int32_t alarm_time;
  /** The meeting start; the meeting end in an end reminder. */
  int32_t meeting_start;
  char title[PLAN_TITLE_SIZE];
  /**
   * true for an end reminder. It uses a padding byte, so alarms and snoozes
   * that v1.10 and older stored keep their size and read as start alarms.
   */
  bool is_end;
} Alarm;

_Static_assert(sizeof(Alarm) == 60, "the stored size of an alarm must not change");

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
 * A new plan waits while a stored alarm or snooze rings within this many
 * seconds. The phone plans no alarm that close (PLAN_WAKEUP_MIN_DELAY_S), so
 * the new plan lacks this ring and a commit would cancel it. The extra 5 s
 * keep the ring when its time comes near while a commit runs.
 */
#define PLAN_HOLD_S (PLAN_WAKEUP_MIN_DELAY_S + 5)

/**
 * Meetings that rang, newest first, by meeting start (unix seconds). Unused
 * entries are 0.
 */
typedef struct {
  int32_t starts[PLAN_MAX_ALARMS];
} RungLog;

/**
 * Tells whether a new plan must wait, because a wakeup of the stored plan
 * rings within PLAN_HOLD_S and the new plan lacks it.
 *
 * @param plan The stored plan.
 * @param snooze_time The pending snooze wakeup, or 0 when there is none.
 * @param now The current time (unix seconds).
 * @return true while the stored plan must stay.
 */
bool plan_must_hold(const Plan *plan, time_t snooze_time, time_t now);

/**
 * Records that a meeting rang. The oldest entry drops out of a full log.
 *
 * @param log The log to change.
 * @param meeting_start The start of the meeting that rang.
 */
void plan_rung_add(RungLog *log, int32_t meeting_start);

/**
 * Tells whether an alarm would ring a meeting a second time. The phone does
 * not know what rang: after a meeting's lead time passed, it plans the alarm
 * at the meeting start (docs/protocol.md).
 *
 * @param log The meetings that rang.
 * @param alarm An alarm of a new plan.
 * @return true for an alarm at the start of a meeting that already rang.
 */
bool plan_is_repeat(const RungLog *log, const Alarm *alarm);

/**
 * Tells whether an end reminder is left out, because a start alarm of the
 * plan or the snooze rings within PLAN_WAKEUP_WINDOW_S (inclusive) of it. A
 * start alarm that is a repeat (plan_is_repeat()) does not ring, so it does
 * not count.
 *
 * @param plan The new plan, with every alarm the phone sent.
 * @param log The meetings that rang.
 * @param snooze_time The pending snooze wakeup, or 0 when there is none.
 * @param alarm An alarm of the plan.
 * @return true for an end reminder to leave out; false for a start alarm.
 */
bool plan_end_is_covered(const Plan *plan, const RungLog *log, time_t snooze_time,
                         const Alarm *alarm);

/**
 * Tells whether an end reminder still ahead blocks a snooze wakeup (Wakeup
 * API window). The end reminder then gives way to the snooze.
 *
 * @param plan The stored plan.
 * @param snooze_time The time of the snooze wakeup.
 * @param now The current time (unix seconds).
 * @return true when an end reminder is within PLAN_WAKEUP_WINDOW_S of it.
 */
bool plan_end_blocks_snooze(const Plan *plan, time_t snooze_time, time_t now);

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
 * Moves a refresh time forward until it is at least PLAN_WAKEUP_WINDOW_S
 * from every alarm time and meeting start of the plan (a snooze rings at a
 * meeting start) and from the snooze time.
 *
 * @param plan The plan whose alarms hold wakeups.
 * @param refresh_time The wanted refresh time (unix seconds).
 * @param snooze_time The pending snooze wakeup, or 0 when there is none.
 * @return The refresh time (unix seconds), never earlier than refresh_time.
 */
time_t plan_clear_refresh_time(const Plan *plan, time_t refresh_time, time_t snooze_time);

/**
 * Picks the time of the fallback refresh wakeup: now + 20 min, moved forward
 * as plan_clear_refresh_time() does (the stored alarms still hold their
 * wakeups).
 *
 * @param plan The stored plan.
 * @param now The current time (unix seconds).
 * @param snooze_time The pending snooze wakeup, or 0 when there is none.
 * @return The fallback refresh time (unix seconds).
 */
time_t plan_fallback_refresh_time(const Plan *plan, time_t now, time_t snooze_time);

/**
 * Picks the time a snooze of a ringing alarm rings again: the meeting start.
 *
 * @param alarm The ringing alarm.
 * @param now The current time (unix seconds).
 * @return The meeting start; 0 when no snooze is possible, because the alarm
 *   rings at the meeting start (lead 0, or a snoozed alarm) or the meeting
 *   starts within PLAN_WAKEUP_MIN_DELAY_S. Up then dismisses.
 */
time_t plan_snooze_time(const Alarm *alarm, time_t now);

/**
 * Tells whether Up can still snooze to a snooze time: the alarm screen shows
 * the zz only while this is true. The same time rule as plan_snooze_check(),
 * so the screen never offers a snooze that the check turns into a dismiss.
 *
 * @param snooze_time The result of plan_snooze_time(); 0 when no snooze is
 *   possible.
 * @param now The current time (unix seconds).
 * @return true when snooze_time is more than PLAN_WAKEUP_MIN_DELAY_S after now.
 */
bool plan_snooze_offered(time_t snooze_time, time_t now);

/**
 * Result of a snooze check.
 */
typedef enum {
  PLAN_SNOOZE_NONE,     // no snooze possible: Up dismisses like the other buttons
  PLAN_SNOOZE_REFUSED,  // a snooze is pending, or another wakeup is within PLAN_WAKEUP_WINDOW_S
  PLAN_SNOOZE_OK,       // the snooze wakeup can be scheduled
} PlanSnooze;

/**
 * Checks a snooze time against the app's other pending wakeups: the stored
 * snooze, the start alarms of the plan that are still ahead and the refresh.
 * The app keeps one snoozed alarm, so a pending snooze refuses a second one.
 * An end reminder never refuses a snooze (plan_end_blocks_snooze()).
 *
 * @param plan The stored plan.
 * @param snooze_time The result of plan_snooze_time().
 * @param pending_snooze_time The time of the stored snooze, or 0 when there
 *   is none. A time at or before now already rang.
 * @param now The current time (unix seconds).
 * @return PLAN_SNOOZE_NONE when snooze_time is 0 or within
 *   PLAN_WAKEUP_MIN_DELAY_S of now, PLAN_SNOOZE_REFUSED when a snooze is
 *   still ahead of now or a pending wakeup is within PLAN_WAKEUP_WINDOW_S of
 *   snooze_time, else PLAN_SNOOZE_OK.
 */
PlanSnooze plan_snooze_check(const Plan *plan, time_t snooze_time, time_t pending_snooze_time,
                             time_t now);
