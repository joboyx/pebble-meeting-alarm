#pragma once

#include <pebble.h>

/**
 * Called when the user long-presses Select to fire a test alarm.
 */
typedef void (*TestAlarmHandler)(void);

/**
 * Pushes the main screen: the stored upcoming alarms and the sync status.
 *
 * @param on_test_alarm Called on a long press of Select.
 */
void main_window_push(TestAlarmHandler on_test_alarm);

/**
 * Reloads the alarms and the sync status from storage. No-op when the main
 * screen is not loaded.
 */
void main_window_refresh(void);
