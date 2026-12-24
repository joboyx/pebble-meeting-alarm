#pragma once

#include <pebble.h>

/**
 * Called when a sync ends: the plan was committed, the phone sent
 * SYNC_ERROR, the plan arrived incomplete, or the phone did not answer.
 *
 * @param committed true when a new plan was committed and its wakeups scheduled.
 */
typedef void (*SyncFinishedHandler)(bool committed);

/**
 * Called when the phone sends TEST_ALARM (the user pressed "Save and test on
 * watch" in the settings page).
 */
typedef void (*SyncTestAlarmHandler)(void);

/**
 * Called when a pattern pick ends.
 *
 * @param pattern The pattern id that was sent.
 * @param saved true when the phone ACKed it and the watch stored it.
 */
typedef void (*SyncPickHandler)(int32_t pattern, bool saved);

/**
 * Opens AppMessage and registers the handlers. Call once at app start,
 * before sync_start().
 *
 * @param on_finished Called each time a sync ends.
 * @param on_test_alarm Called when the phone asks for a test alarm.
 */
void sync_init(SyncFinishedHandler on_finished, SyncTestAlarmHandler on_test_alarm);

/**
 * Sends REQUEST_SYNC to the phone (retried on outbox failure) and commits
 * the plan that comes back (docs/protocol.md). No-op while a sync runs.
 */
void sync_start(void);

/**
 * Schedules the stored plan's wakeups again around the stored snooze. An end
 * reminder that gives way to the snooze leaves the stored plan.
 *
 * @return true when the snooze wakeup is scheduled; false when the Wakeup API
 *   refused it (the snooze is then forgotten).
 */
bool sync_reschedule(void);

/**
 * Tells whether a sync is waiting for the phone.
 *
 * @return true from sync_start() until the sync ends.
 */
bool sync_is_running(void);

/**
 * Sends PATTERN_PICK to the phone, which saves the pattern in its settings.
 * Only after the phone ACKs does the watch store the pattern: the phone's
 * settings come back with every sync, so a pattern the phone did not save
 * would not last.
 *
 * @param pattern The pattern id (pattern.h).
 * @param on_done Called once: saved on the ACK, not saved when the message
 *   cannot be sent or the phone does not ACK it (the stored pattern stays).
 */
void sync_pick_pattern(int32_t pattern, SyncPickHandler on_done);
