#include "store.h"

// Persistent storage keys. Alarm i is stored under KEY_ALARM_BASE + i.
enum {
  KEY_ALARM_COUNT = 1,
  KEY_REFRESH_TIME = 2,
  KEY_LAST_SYNC = 3,
  KEY_LAST_ERROR = 4,
  KEY_ALARM_BASE = 10,
};

void store_load_plan(Plan *plan) {
  memset(plan, 0, sizeof(*plan));
  plan->count = persist_read_int(KEY_ALARM_COUNT);
  plan->refresh_time = persist_read_int(KEY_REFRESH_TIME);
  for (uint8_t i = 0; i < plan->count; i++) {
    persist_read_data(KEY_ALARM_BASE + i, &plan->alarms[i], sizeof(Alarm));
  }
}

void store_commit_plan(const Plan *plan, time_t synced_at) {
  for (uint8_t i = 0; i < plan->count; i++) {
    persist_write_data(KEY_ALARM_BASE + i, &plan->alarms[i], sizeof(Alarm));
  }
  for (uint8_t i = plan->count; i < PLAN_MAX_ALARMS; i++) {
    persist_delete(KEY_ALARM_BASE + i);
  }
  persist_write_int(KEY_ALARM_COUNT, plan->count);
  persist_write_int(KEY_REFRESH_TIME, plan->refresh_time);
  persist_write_int(KEY_LAST_SYNC, synced_at);
  persist_delete(KEY_LAST_ERROR);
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
