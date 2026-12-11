#pragma once

#include <pebble.h>

#include "plan.h"

/**
 * Size of the last-error buffer: SYNC_ERROR is at most 32 bytes plus the terminator.
 */
#define STORE_ERROR_SIZE 33

/**
 * Reads the committed plan from persistent storage.
 *
 * @param plan Receives the plan; an empty plan when none was ever committed.
 */
void store_load_plan(Plan *plan);

/**
 * Writes a complete plan to persistent storage, records the sync time and
 * clears the last error.
 *
 * @param plan The plan to commit.
 * @param synced_at The time of the successful sync (unix seconds).
 */
void store_commit_plan(const Plan *plan, time_t synced_at);

/**
 * Reads the time of the last successful sync.
 *
 * @return Unix seconds, or 0 when the app never synced.
 */
time_t store_last_sync(void);

/**
 * Records the SYNC_ERROR text of the last failed sync.
 *
 * @param text The reason the phone sent.
 */
void store_set_error(const char *text);

/**
 * Reads the text of the last failed sync.
 *
 * @param buffer Receives the text; empty when the last sync succeeded.
 * @param size Size of buffer.
 */
void store_get_error(char *buffer, size_t size);
