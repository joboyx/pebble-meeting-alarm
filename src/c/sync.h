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
 * Opens AppMessage and registers the handler. Call once at app start,
 * before sync_start().
 *
 * @param on_finished Called each time a sync ends.
 */
void sync_init(SyncFinishedHandler on_finished);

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
