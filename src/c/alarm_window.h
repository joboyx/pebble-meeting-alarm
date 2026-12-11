#pragma once

#include <pebble.h>

#include "plan.h"

/**
 * Called when the user dismisses the alarm (any button).
 */
typedef void (*AlarmDismissedHandler)(void);

/**
 * Shows the alarm screen for one meeting and starts ringing. There is one
 * alarm screen: a second alarm while it shows replaces its meeting and
 * restarts the ring.
 *
 * @param alarm The meeting to show; copied.
 * @param on_dismissed Called when the user dismisses the alarm.
 */
void alarm_window_show(const Alarm *alarm, AlarmDismissedHandler on_dismissed);

/**
 * Removes the alarm screen from the window stack and stops the ring.
 */
void alarm_window_close(void);
