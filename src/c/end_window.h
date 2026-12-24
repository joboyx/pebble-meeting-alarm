#pragma once

#include <pebble.h>

#include "plan.h"

/**
 * Called when the end reminder is done: its time passed or a button closed it.
 */
typedef void (*EndReminderDoneHandler)(void);

/**
 * Shows the end reminder of one meeting and buzzes once (ringer_end_buzz()).
 * It closes by itself after a few seconds; any button closes it at once. There
 * is no repeat, no snooze and no missed screen.
 *
 * @param reminder The end reminder to show; copied.
 * @param on_done Called once when the screen is done. The screen stays until
 *   end_window_close() or the app exits, so a sync can end first.
 */
void end_window_show(const Alarm *reminder, EndReminderDoneHandler on_done);

/**
 * Removes the end reminder screen from the window stack.
 */
void end_window_close(void);
