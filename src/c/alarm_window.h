#pragma once

#include <pebble.h>

#include "plan.h"

/**
 * Called when the user dismisses the alarm, or after a snooze was scheduled.
 */
typedef void (*AlarmDismissedHandler)(void);

/**
 * Called when the user presses Up while the snooze is offered. Schedules the
 * snooze wakeup.
 *
 * @return PLAN_SNOOZE_OK when the snooze is scheduled, PLAN_SNOOZE_REFUSED
 *   when another wakeup is too close (the alarm keeps ringing), or
 *   PLAN_SNOOZE_NONE when no snooze is possible (Up dismisses).
 */
typedef PlanSnooze (*AlarmSnoozeHandler)(void);

/**
 * Shows the alarm screen for one meeting and starts ringing with the stored
 * settings. There is one alarm screen: a second alarm while it shows replaces
 * its meeting and restarts the ring.
 *
 * With the snooze setting on and a snooze possible (plan_snooze_time()), Up
 * snoozes and the other buttons dismiss; otherwise any button dismisses.
 *
 * @param alarm The meeting to show; copied.
 * @param test true for the test alarm: the screen names the vibration and the
 *   ring limit instead of the start time.
 * @param on_dismissed Called when the user dismisses the alarm or it snoozed.
 * @param on_snooze Called when the user presses Up to snooze.
 */
void alarm_window_show(const Alarm *alarm, bool test, AlarmDismissedHandler on_dismissed,
                       AlarmSnoozeHandler on_snooze);

/**
 * Tells whether the alarm screen shows: ringing, snoozed, missed or dismissed.
 *
 * @return true while the alarm screen is on the window stack.
 */
bool alarm_window_is_open(void);

/**
 * Removes the alarm screen from the window stack and stops the ring.
 */
void alarm_window_close(void);
