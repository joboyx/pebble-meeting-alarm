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
 * Tells whether a sync is waiting for the phone.
 *
 * @return true from sync_start() until the sync ends.
 */
bool sync_is_running(void);
