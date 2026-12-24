#include "sync.h"

#include "glance.h"
#include "plan.h"
#include "store.h"

/*
 * The phone's JS can take a few seconds to start after the watch app opens.
 * A REQUEST_SYNC sent before that either fails or is ACKed and then dropped
 * (the emulator does the latter), so it is sent again this often, this many
 * times, until the phone's first message arrives. The phone ignores a
 * REQUEST_SYNC while its sync runs, so a repeat is harmless.
 */
#define REQUEST_RETRY_MS 3000
#define REQUEST_MAX_TRIES 10
// Once the phone answered, the sync ends when no message comes for this long
// (for example Bluetooth dropped mid-plan).
#define REPLY_TIMEOUT_MS 30000
// One alarm message: 4 tuples, the largest a 49-byte title.
#define INBOX_SIZE 256
#define OUTBOX_SIZE 64

static SyncFinishedHandler s_on_finished;
static SyncTestAlarmHandler s_on_test_alarm;
static SyncPickHandler s_on_pick;
static bool s_running;
// true once a message of the phone arrived during this sync.
static bool s_answered;
static int s_tries;
static AppTimer *s_timer;
// The plan being received; committed only when complete.
static Plan s_incoming;
static uint32_t s_received_mask;

static void prv_send_request(void *context);

static void prv_cancel_timer(void) {
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
}

static void prv_finish(bool committed) {
  prv_cancel_timer();
  s_running = false;
  s_on_finished(committed);
}

static void prv_reply_timeout(void *context) {
  s_timer = NULL;
  APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: no answer from the phone");
  prv_finish(false);
}

static void prv_wait_for_reply(void) {
  prv_cancel_timer();
  s_timer = app_timer_register(REPLY_TIMEOUT_MS, prv_reply_timeout, NULL);
}

static void prv_retry_request(void) {
  prv_cancel_timer();
  if (s_tries >= REQUEST_MAX_TRIES) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: no answer from the phone after %d tries", s_tries);
    prv_finish(false);
    return;
  }
  s_timer = app_timer_register(REQUEST_RETRY_MS, prv_send_request, NULL);
}

static void prv_request_failed(AppMessageResult reason) {
  if (!s_running || s_answered) {
    return;
  }
  APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: REQUEST_SYNC try %d failed: %d", s_tries, (int)reason);
  prv_retry_request();
}

static void prv_send_request(void *context) {
  s_timer = NULL;
  s_tries++;
  DictionaryIterator *iter;
  AppMessageResult result = app_message_outbox_begin(&iter);
  if (result == APP_MSG_OK) {
    dict_write_int8(iter, MESSAGE_KEY_REQUEST_SYNC, 1);
    result = app_message_outbox_send();
  }
  if (result != APP_MSG_OK) {
    prv_request_failed(result);
  }
}

static int32_t prv_int(const Tuple *tuple) {
  // PebbleKit JS sends every number as a signed 4-byte int.
  return tuple->value->int32;
}

/*
 * wakeup_cancel_all() also cancels a pending snooze: schedule it again first,
 * as the user asked for it. A snooze whose time passed is forgotten.
 *
 * Returns the snooze time, or 0 when there is none.
 */
static time_t prv_reschedule_snooze(void) {
  SnoozedAlarm snoozed;
  if (!store_get_snooze(&snoozed)) {
    return 0;
  }
  const time_t snooze_time = snoozed.alarm.alarm_time;
  const WakeupId id = wakeup_schedule(snooze_time, PLAN_SNOOZE_COOKIE, true);
  if (id < 0) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: snooze at %ld refused: %ld; dropped", (long)snooze_time,
            (long)id);
    store_clear_snooze();
    return 0;
  }
  return snooze_time;
}

/*
 * Schedules the plan's wakeups. An alarm at the start of a meeting that
 * already rang is left out, and so is an end reminder beside a start alarm or
 * the snooze (plan_end_is_covered()). An alarm whose wakeup is refused (within 60 s of
 * the snooze, or its time passed while the plan arrived) will not ring, so it
 * is left out too; the kept alarms move up so that each wakeup cookie stays
 * the alarm's index.
 */
static void prv_schedule_wakeups(Plan *plan) {
  wakeup_cancel_all();
  const time_t snooze_time = prv_reschedule_snooze();
  RungLog rung;
  store_load_rung(&rung);
  // The loop moves alarms up in the plan, so the check reads a copy. Static: the app stack is small.
  static Plan sent;
  sent = *plan;
  uint8_t kept = 0;
  for (uint8_t i = 0; i < sent.count; i++) {
    const Alarm *alarm = &sent.alarms[i];
    if (plan_is_repeat(&rung, alarm)) {
      APP_LOG(APP_LOG_LEVEL_INFO, "Sync: alarm %d at %ld already rang; left out", i,
              (long)alarm->alarm_time);
      continue;
    }
    if (plan_end_is_covered(&sent, &rung, snooze_time, alarm)) {
      APP_LOG(APP_LOG_LEVEL_INFO, "Sync: end reminder %d at %ld is beside an alarm; left out", i,
              (long)alarm->alarm_time);
      continue;
    }
    // Only a start alarm is worth the system's "wakeup missed" message.
    const WakeupId id = wakeup_schedule(alarm->alarm_time, kept, !alarm->is_end);
    if (id < 0) {
      APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: alarm %d at %ld refused: %ld; left out", i,
              (long)alarm->alarm_time, (long)id);
      continue;
    }
    plan->alarms[kept++] = *alarm;
  }
  plan->count = kept;
  // The phone keeps the refresh clear of the alarms, but not of the snooze.
  plan->refresh_time = plan_clear_refresh_time(plan, plan->refresh_time, snooze_time);
  const WakeupId id = wakeup_schedule(plan->refresh_time, PLAN_REFRESH_COOKIE, false);
  if (id < 0) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: refresh at %ld refused: %ld", (long)plan->refresh_time,
            (long)id);
  }
}

bool sync_reschedule(void) {
  // Static: the app stack is small, and the snooze check above this call holds a plan too.
  static Plan plan;
  store_load_plan(&plan);
  prv_schedule_wakeups(&plan);
  store_save_plan(&plan);
  return store_snooze_time() != 0;
}

/*
 * Tells whether an alarm or snooze is about to ring, so the stored plan must
 * stay. The ring starts the next sync.
 */
static bool prv_must_hold(void) {
  Plan stored;
  store_load_plan(&stored);
  return plan_must_hold(&stored, store_snooze_time(), time(NULL));
}

static bool prv_commit(int32_t count, int32_t refresh_time) {
  if (!plan_is_complete(s_received_mask, count)) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: incomplete plan (count %ld, mask 0x%lx); kept old plan",
            (long)count, (unsigned long)s_received_mask);
    return false;
  }
  if (prv_must_hold()) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Sync: an alarm is about to ring; kept old plan");
    return false;
  }
  s_incoming.count = count;
  s_incoming.refresh_time = refresh_time;
  prv_schedule_wakeups(&s_incoming);
  store_commit_plan(&s_incoming, time(NULL));
  glance_update(&s_incoming);
  APP_LOG(APP_LOG_LEVEL_INFO, "Sync: committed %d of %ld alarms, refresh at %ld", s_incoming.count,
          (long)count, (long)refresh_time);
  return true;
}

static void prv_store_alarm(DictionaryIterator *iter, int32_t index) {
  if (index < 0 || index >= PLAN_MAX_ALARMS) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: alarm index %ld out of range", (long)index);
    return;
  }
  const Tuple *alarm_time = dict_find(iter, MESSAGE_KEY_ALARM_TIME);
  const Tuple *meeting_start = dict_find(iter, MESSAGE_KEY_MEETING_START);
  // An end reminder has MEETING_END in place of MEETING_START.
  const Tuple *meeting_end = dict_find(iter, MESSAGE_KEY_MEETING_END);
  const Tuple *title = dict_find(iter, MESSAGE_KEY_TITLE);
  if (!alarm_time || (!meeting_start && !meeting_end) || !title) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: alarm %ld message lacks a field", (long)index);
    return;
  }
  Alarm *alarm = &s_incoming.alarms[index];
  alarm->alarm_time = prv_int(alarm_time);
  alarm->is_end = meeting_end != NULL;
  alarm->meeting_start = prv_int(alarm->is_end ? meeting_end : meeting_start);
  strncpy(alarm->title, title->value->cstring, PLAN_TITLE_SIZE - 1);
  alarm->title[PLAN_TITLE_SIZE - 1] = '\0';
  s_received_mask |= 1u << index;
}

static int32_t prv_int_or(DictionaryIterator *iter, uint32_t key, int32_t fallback) {
  const Tuple *tuple = dict_find(iter, key);
  return tuple ? prv_int(tuple) : fallback;
}

/*
 * Alarms off: no alarm, snooze or refresh wakeup stays, and the stored plan
 * is empty. The next launch syncs again and gets the settings anew.
 */
static void prv_turn_off(void) {
  wakeup_cancel_all();
  store_clear_snooze();
  Plan empty;
  memset(&empty, 0, sizeof(empty));
  store_commit_plan(&empty, time(NULL));
  glance_update_off();
  APP_LOG(APP_LOG_LEVEL_INFO, "Sync: alarms off; every wakeup cancelled");
}

/*
 * Stores the settings message. Returns true when alarms are off: then no
 * plan follows and the sync ends.
 */
static bool prv_store_settings(DictionaryIterator *iter, const Tuple *enabled) {
  AlarmSettings settings;
  store_load_settings(&settings);
  settings.enabled = prv_int(enabled) != 0;
  settings.pattern = prv_int_or(iter, MESSAGE_KEY_PATTERN, settings.pattern);
  settings.ring_s = prv_int_or(iter, MESSAGE_KEY_RING_S, settings.ring_s);
  settings.gap_ms = prv_int_or(iter, MESSAGE_KEY_GAP_MS, settings.gap_ms);
  settings.backlight = prv_int_or(iter, MESSAGE_KEY_BACKLIGHT, settings.backlight) != 0;
  settings.snooze = prv_int_or(iter, MESSAGE_KEY_SNOOZE, settings.snooze) != 0;
  store_save_settings(&settings);
  APP_LOG(APP_LOG_LEVEL_INFO, "Sync: settings on %d, pattern %ld, ring %ld s, pause %ld ms, "
          "backlight %d, snooze %d", settings.enabled, (long)settings.pattern,
          (long)settings.ring_s, (long)settings.gap_ms, settings.backlight, settings.snooze);
  if (!settings.enabled) {
    prv_turn_off();
  }
  return !settings.enabled;
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  if (s_running) {
    s_answered = true;
    prv_wait_for_reply();
  }
  const Tuple *enabled = dict_find(iter, MESSAGE_KEY_ENABLED);
  if (enabled && prv_store_settings(iter, enabled)) {
    prv_finish(true);
    return;
  }
  if (dict_find(iter, MESSAGE_KEY_TEST_ALARM)) {
    s_on_test_alarm();
    return;
  }
  const Tuple *error = dict_find(iter, MESSAGE_KEY_SYNC_ERROR);
  if (error) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: phone error '%s'; kept old plan", error->value->cstring);
    store_set_error(error->value->cstring);
    prv_finish(false);
    return;
  }
  const Tuple *index = dict_find(iter, MESSAGE_KEY_ALARM_INDEX);
  if (index) {
    prv_store_alarm(iter, prv_int(index));
  }
  if (dict_find(iter, MESSAGE_KEY_SYNC_DONE)) {
    const Tuple *count = dict_find(iter, MESSAGE_KEY_ALARM_COUNT);
    const Tuple *refresh = dict_find(iter, MESSAGE_KEY_REFRESH_TIME);
    const bool committed = count && refresh && prv_commit(prv_int(count), prv_int(refresh));
    s_received_mask = 0;
    prv_finish(committed);
  }
}

static void prv_inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: inbox dropped a message: %d", (int)reason);
}

static void prv_pick_saved(int32_t pattern) {
  AlarmSettings settings;
  store_load_settings(&settings);
  settings.pattern = pattern;
  store_save_settings(&settings);
  APP_LOG(APP_LOG_LEVEL_INFO, "Pattern pick %ld: phone ACK, stored", (long)pattern);
  s_on_pick(pattern, true);
}

static void prv_pick_failed(int32_t pattern, AppMessageResult reason) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "Pattern pick %ld not saved: %d", (long)pattern, (int)reason);
  s_on_pick(pattern, false);
}

static void prv_outbox_sent(DictionaryIterator *iter, void *context) {
  const Tuple *pick = dict_find(iter, MESSAGE_KEY_PATTERN_PICK);
  if (pick) {
    prv_pick_saved(prv_int(pick));
    return;
  }
  // An ACK does not prove the phone's JS got the request: send it again
  // until the phone's first message arrives.
  if (s_running && !s_answered) {
    prv_retry_request();
  }
}

static void prv_outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  const Tuple *pick = dict_find(iter, MESSAGE_KEY_PATTERN_PICK);
  if (pick) {
    prv_pick_failed(prv_int(pick), reason);
    return;
  }
  prv_request_failed(reason);
}

void sync_init(SyncFinishedHandler on_finished, SyncTestAlarmHandler on_test_alarm) {
  s_on_finished = on_finished;
  s_on_test_alarm = on_test_alarm;
  app_message_register_inbox_received(prv_inbox_received);
  app_message_register_inbox_dropped(prv_inbox_dropped);
  app_message_register_outbox_sent(prv_outbox_sent);
  app_message_register_outbox_failed(prv_outbox_failed);
  app_message_open(INBOX_SIZE, OUTBOX_SIZE);
}

void sync_start(void) {
  if (s_running) {
    return;
  }
  s_running = true;
  s_answered = false;
  s_tries = 0;
  s_received_mask = 0;
  prv_send_request(NULL);
}

bool sync_is_running(void) {
  return s_running;
}

void sync_pick_pattern(int32_t pattern, SyncPickHandler on_done) {
  s_on_pick = on_done;
  DictionaryIterator *iter;
  AppMessageResult result = app_message_outbox_begin(&iter);
  if (result == APP_MSG_OK) {
    dict_write_int32(iter, MESSAGE_KEY_PATTERN_PICK, pattern);
    result = app_message_outbox_send();
  }
  if (result != APP_MSG_OK) {
    prv_pick_failed(pattern, result);
  }
}
