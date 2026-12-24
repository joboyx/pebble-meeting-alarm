#pragma once

#include <pebble.h>

#include "plan.h"

/**
 * Size of the last-error buffer: SYNC_ERROR is at most 32 bytes plus the terminator.
 */
#define STORE_ERROR_SIZE 33

/**
 * Alarm settings the phone sends with each sync (docs/protocol.md).
 */
typedef struct {
  /** false: no alarms and no syncs are planned. */
  bool enabled;
  /** Vibration pattern id, see pattern.h. */
  int32_t pattern;
  /** The ring stops by itself after this many seconds. */
  int32_t ring_s;
  /** Pause between two rounds of the pattern, in ms. */
  int32_t gap_ms;
  /** Backlight on while the alarm rings. */
  bool backlight;
  /** Up snoozes the alarm to the meeting start. */
  bool snooze;
} AlarmSettings;

/**
 * An alarm that the user snoozed: it rings again at its meeting start.
 */
typedef struct {
  /** The meeting; alarm_time is the snooze time (the meeting start). */
  Alarm alarm;
  /** true for a snoozed test alarm. */
  bool test;
} SnoozedAlarm;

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
 * Writes a plan whose wakeups changed on the watch, with no sync: the sync
 * time and the last error stay.
 *
 * @param plan The plan to store.
 */
void store_save_plan(const Plan *plan);

/**
 * Replaces the stored refresh time, for a refresh wakeup scheduled outside a
 * commit (the fallback refresh).
 *
 * @param refresh_time Unix seconds of the scheduled refresh wakeup.
 */
void store_set_refresh_time(time_t refresh_time);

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

/**
 * Reads the alarm settings.
 *
 * @param settings Receives the settings; the defaults (Reveille, 2 min,
 *   2 s pause, backlight and snooze on) when the phone never sent any.
 */
void store_load_settings(AlarmSettings *settings);

/**
 * Writes the alarm settings.
 *
 * @param settings The settings the phone sent.
 */
void store_save_settings(const AlarmSettings *settings);

/**
 * Records the snoozed alarm, so the snooze wakeup can show it.
 *
 * @param snoozed The alarm; its alarm_time is the snooze wakeup time.
 */
void store_set_snooze(const SnoozedAlarm *snoozed);

/**
 * Reads the snoozed alarm.
 *
 * @param snoozed Receives the alarm when there is one.
 * @return true when a snooze is recorded.
 */
bool store_get_snooze(SnoozedAlarm *snoozed);

/**
 * Reads when the pending snooze rings.
 *
 * @return Unix seconds, or 0 when no snooze is recorded.
 */
time_t store_snooze_time(void);

/**
 * Forgets the snoozed alarm (it rang, or alarms were turned off).
 */
void store_clear_snooze(void);

/**
 * Reads the meetings that rang.
 *
 * @param log Receives the log; all entries 0 when nothing rang yet.
 */
void store_load_rung(RungLog *log);

/**
 * Records that a meeting rang, so a later sync does not ring it again at its
 * start.
 *
 * @param meeting_start The start of the meeting (unix seconds).
 */
void store_add_rung(int32_t meeting_start);
