#include "store.h"

// Persistent storage keys. Alarm i is stored under KEY_ALARM_BASE + i.
enum {
  KEY_ALARM_COUNT = 1,
  KEY_REFRESH_TIME = 2,
  KEY_LAST_SYNC = 3,
  KEY_LAST_ERROR = 4,
  KEY_SETTINGS = 5,
  KEY_SNOOZE = 6,
  KEY_RUNG = 7,
  KEY_ALARM_BASE = 10,
};

static const AlarmSettings DEFAULT_SETTINGS = {
  .enabled = true,
  .pattern = 0,
  .ring_s = 120,
  .gap_ms = 2000,
  .backlight = true,
  .snooze = true,
};

void store_load_plan(Plan *plan) {
  memset(plan, 0, sizeof(*plan));
  plan->count = persist_read_int(KEY_ALARM_COUNT);
  // Legacy: v1.0 stored up to 7 alarms; the 7th is dropped until the next sync.
  if (plan->count > PLAN_MAX_ALARMS) {
    plan->count = PLAN_MAX_ALARMS;
  }
  plan->refresh_time = persist_read_int(KEY_REFRESH_TIME);
  for (uint8_t i = 0; i < plan->count; i++) {
    persist_read_data(KEY_ALARM_BASE + i, &plan->alarms[i], sizeof(Alarm));
  }
}

void store_save_plan(const Plan *plan) {
  for (uint8_t i = 0; i < plan->count; i++) {
    persist_write_data(KEY_ALARM_BASE + i, &plan->alarms[i], sizeof(Alarm));
  }
  for (uint8_t i = plan->count; i < PLAN_MAX_ALARMS; i++) {
    persist_delete(KEY_ALARM_BASE + i);
  }
  persist_write_int(KEY_ALARM_COUNT, plan->count);
  persist_write_int(KEY_REFRESH_TIME, plan->refresh_time);
}

void store_commit_plan(const Plan *plan, time_t synced_at) {
  store_save_plan(plan);
  persist_write_int(KEY_LAST_SYNC, synced_at);
  persist_delete(KEY_LAST_ERROR);
}

void store_set_refresh_time(time_t refresh_time) {
  persist_write_int(KEY_REFRESH_TIME, refresh_time);
}

time_t store_last_sync(void) {
  return persist_read_int(KEY_LAST_SYNC);
}

void store_set_error(const char *text) {
  persist_write_string(KEY_LAST_ERROR, text);
}

void store_get_error(char *buffer, size_t size) {
  buffer[0] = '\0';
  if (persist_exists(KEY_LAST_ERROR)) {
    persist_read_string(KEY_LAST_ERROR, buffer, size);
  }
}

void store_load_settings(AlarmSettings *settings) {
  *settings = DEFAULT_SETTINGS;
  if (persist_exists(KEY_SETTINGS)) {
    persist_read_data(KEY_SETTINGS, settings, sizeof(*settings));
  }
}

void store_save_settings(const AlarmSettings *settings) {
  persist_write_data(KEY_SETTINGS, settings, sizeof(*settings));
}

void store_set_snooze(const SnoozedAlarm *snoozed) {
  persist_write_data(KEY_SNOOZE, snoozed, sizeof(*snoozed));
}

bool store_get_snooze(SnoozedAlarm *snoozed) {
  if (!persist_exists(KEY_SNOOZE)) {
    return false;
  }
  persist_read_data(KEY_SNOOZE, snoozed, sizeof(*snoozed));
  return true;
}

time_t store_snooze_time(void) {
  SnoozedAlarm snoozed;
  return store_get_snooze(&snoozed) ? snoozed.alarm.alarm_time : 0;
}

void store_clear_snooze(void) {
  persist_delete(KEY_SNOOZE);
}

void store_load_rung(RungLog *log) {
  memset(log, 0, sizeof(*log));
  persist_read_data(KEY_RUNG, log, sizeof(*log));
}

void store_add_rung(int32_t meeting_start) {
  RungLog log;
  store_load_rung(&log);
  plan_rung_add(&log, meeting_start);
  persist_write_data(KEY_RUNG, &log, sizeof(log));
}
