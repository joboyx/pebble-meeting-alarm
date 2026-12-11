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
 * Schedules the plan's wakeups. An alarm whose wakeup is refused (another
 * app's wakeup within 60 s, or its time passed while the plan arrived) will
 * not ring, so it is left out of the plan; the kept alarms move up so that
 * each wakeup cookie stays the alarm's index.
 */
static void prv_schedule_wakeups(Plan *plan) {
  wakeup_cancel_all();
  uint8_t kept = 0;
  for (uint8_t i = 0; i < plan->count; i++) {
    const WakeupId id = wakeup_schedule(plan->alarms[i].alarm_time, kept, true);
    if (id < 0) {
      APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: alarm %d at %ld refused: %ld; left out", i,
              (long)plan->alarms[i].alarm_time, (long)id);
      continue;
    }
    plan->alarms[kept++] = plan->alarms[i];
  }
  plan->count = kept;
  const WakeupId id = wakeup_schedule(plan->refresh_time, PLAN_REFRESH_COOKIE, false);
  if (id < 0) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: refresh at %ld refused: %ld", (long)plan->refresh_time,
            (long)id);
  }
}

static bool prv_commit(int32_t count, int32_t refresh_time) {
  if (!plan_is_complete(s_received_mask, count)) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: incomplete plan (count %ld, mask 0x%lx); kept old plan",
            (long)count, (unsigned long)s_received_mask);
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
  const Tuple *title = dict_find(iter, MESSAGE_KEY_TITLE);
  if (!alarm_time || !meeting_start || !title) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Sync: alarm %ld message lacks a field", (long)index);
    return;
  }
  Alarm *alarm = &s_incoming.alarms[index];
  alarm->alarm_time = prv_int(alarm_time);
  alarm->meeting_start = prv_int(meeting_start);
  strncpy(alarm->title, title->value->cstring, PLAN_TITLE_SIZE - 1);
  alarm->title[PLAN_TITLE_SIZE - 1] = '\0';
  s_received_mask |= 1u << index;
}

static void prv_inbox_received(DictionaryIterator *iter, void *context) {
  if (s_running) {
    s_answered = true;
    prv_wait_for_reply();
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

static void prv_outbox_sent(DictionaryIterator *iter, void *context) {
  // An ACK does not prove the phone's JS got the request: send it again
  // until the phone's first message arrives.
  if (s_running && !s_answered) {
    prv_retry_request();
  }
}

static void prv_outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  prv_request_failed(reason);
}

void sync_init(SyncFinishedHandler on_finished) {
  s_on_finished = on_finished;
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
