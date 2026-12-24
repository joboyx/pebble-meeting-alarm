#include <pebble.h>

#include "alarm_window.h"
#include "end_window.h"
#include "main_window.h"
#include "plan.h"
#include "ringer.h"
#include "store.h"
#include "sync.h"

/*
 * App entry: picks the screen from the launch reason and decides when a
 * wakeup launch exits. Every launch also syncs the plan with the phone.
 */

// A refresh wakeup exits after the sync ends, or after this long.
#define REFRESH_EXIT_TIMEOUT_MS 30000
// A dismissed alarm from a wakeup exits after the sync ends, or after this long.
#define DISMISS_EXIT_TIMEOUT_MS 10000

typedef enum {
  MODE_USER,     // opened by the user: stay open
  MODE_REFRESH,  // opened by the refresh wakeup: exit after the sync
  MODE_ALARM,    // opened by an alarm or end reminder wakeup: exit after dismiss and sync
} LaunchMode;

static LaunchMode s_mode;
static bool s_alarm_dismissed;
static AppTimer *s_exit_timer;
static Window *s_sync_window;
static TextLayer *s_sync_text_layer;
// The alarm on the alarm screen, kept for a snooze.
static SnoozedAlarm s_ringing;

static void prv_exit(void *context) {
  s_exit_timer = NULL;
  window_stack_pop_all(true);
}

static void prv_exit_later(uint32_t delay_ms) {
  if (!s_exit_timer) {
    s_exit_timer = app_timer_register(delay_ms, prv_exit, NULL);
  }
}

// Ends a wakeup launch once its sync ends.
static void prv_exit_after_sync(void) {
  s_alarm_dismissed = true;
  if (sync_is_running()) {
    prv_exit_later(DISMISS_EXIT_TIMEOUT_MS);
  } else {
    prv_exit(NULL);
  }
}

static void prv_alarm_dismissed(void) {
  if (s_mode == MODE_ALARM) {
    prv_exit_after_sync();
  } else {
    // Opened by the user (real or test alarm): go back to the main screen.
    alarm_window_close();
  }
}

static void prv_end_reminder_done(void) {
  if (s_mode == MODE_ALARM) {
    prv_exit_after_sync();
  } else {
    end_window_close();
  }
}

static void prv_sync_finished(bool committed) {
  main_window_refresh();
  if ((s_mode == MODE_REFRESH && window_stack_get_top_window() == s_sync_window) ||
      (s_mode == MODE_ALARM && s_alarm_dismissed)) {
    prv_exit(NULL);
  }
}

/*
 * Up on the alarm screen: schedules the snooze wakeup at the meeting start
 * and records the alarm, so the snooze launch can show it again.
 */
static PlanSnooze prv_snooze(void) {
  const time_t now = time(NULL);
  Plan plan;
  store_load_plan(&plan);
  const time_t snooze_time = plan_snooze_time(&s_ringing.alarm, now);
  const PlanSnooze result = plan_snooze_check(&plan, snooze_time, store_snooze_time(), now);
  if (result == PLAN_SNOOZE_REFUSED) {
    APP_LOG(APP_LOG_LEVEL_WARNING,
            "Snooze at %ld refused: a snooze is pending, or another wakeup is within 60 s",
            (long)snooze_time);
  }
  if (result != PLAN_SNOOZE_OK) {
    return result;
  }
  SnoozedAlarm snoozed = s_ringing;
  snoozed.alarm.alarm_time = snooze_time;
  if (plan_end_blocks_snooze(&plan, snooze_time, now)) {
    // The end of the meeting before it: the snooze takes its place.
    store_set_snooze(&snoozed);
    APP_LOG(APP_LOG_LEVEL_INFO, "Snooze at %ld replaces an end reminder", (long)snooze_time);
    return sync_reschedule() ? PLAN_SNOOZE_OK : PLAN_SNOOZE_REFUSED;
  }
  const WakeupId id = wakeup_schedule(snooze_time, PLAN_SNOOZE_COOKIE, true);
  if (id < 0) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Snooze at %ld refused: %ld", (long)snooze_time, (long)id);
    return PLAN_SNOOZE_REFUSED;
  }
  store_set_snooze(&snoozed);
  APP_LOG(APP_LOG_LEVEL_INFO, "Snooze wakeup %ld at %ld", (long)id, (long)snooze_time);
  return PLAN_SNOOZE_OK;
}

static void prv_ring(void) {
  alarm_window_show(&s_ringing.alarm, s_ringing.test, prv_alarm_dismissed, prv_snooze);
}

static void prv_test_alarm(void) {
  const time_t now = time(NULL);
  memset(&s_ringing, 0, sizeof(s_ringing));
  s_ringing.alarm.alarm_time = now;
  s_ringing.alarm.meeting_start = now + 60;
  strncpy(s_ringing.alarm.title, "Test alarm", sizeof(s_ringing.alarm.title) - 1);
  s_ringing.test = true;
  APP_LOG(APP_LOG_LEVEL_INFO, "Test alarm");
  prv_ring();
}

/**
 * Finds the alarm for a wakeup cookie: a stored plan alarm, or the snoozed
 * alarm. A snoozed alarm is used up when it rings.
 *
 * @return false when the cookie points at no stored alarm.
 */
static bool prv_find_alarm(int32_t cookie, SnoozedAlarm *found) {
  memset(found, 0, sizeof(*found));
  if (cookie == PLAN_SNOOZE_COOKIE) {
    if (!store_get_snooze(found)) {
      return false;
    }
    store_clear_snooze();
    return true;
  }
  Plan plan;
  store_load_plan(&plan);
  const Alarm *alarm = plan_alarm_for_cookie(&plan, cookie);
  if (!alarm) {
    return false;
  }
  found->alarm = *alarm;
  return true;
}

/**
 * Shows the alarm or end reminder for a wakeup cookie. An end reminder never
 * replaces the alarm screen: beside a missed alarm it only buzzes, and while
 * an alarm rings it does nothing.
 *
 * @return false when the cookie is no alarm of the stored plan.
 */
static bool prv_show_alarm(int32_t cookie) {
  SnoozedAlarm found;
  if (!prv_find_alarm(cookie, &found)) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Wakeup cookie %ld is no stored alarm", (long)cookie);
    return false;
  }
  if (found.alarm.is_end && alarm_window_is_open()) {
    if (!ringer_is_ringing()) {
      ringer_end_buzz();
    }
    return true;
  }
  if (s_mode != MODE_USER) {
    // A pending exit (refresh done, or an earlier alarm dismissed) must not cut this ring.
    s_mode = MODE_ALARM;
    s_alarm_dismissed = false;
    if (s_exit_timer) {
      app_timer_cancel(s_exit_timer);
      s_exit_timer = NULL;
    }
  }
  if (found.alarm.is_end) {
    end_window_show(&found.alarm, prv_end_reminder_done);
    return true;
  }
  s_ringing = found;
  if (!found.test) {
    store_add_rung(found.alarm.meeting_start);
  }
  prv_ring();
  return true;
}

static void prv_sync_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  s_sync_text_layer = text_layer_create(GRect(0, bounds.size.h / 2 - 20, bounds.size.w, 40));
  text_layer_set_font(s_sync_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
  text_layer_set_text_alignment(s_sync_text_layer, GTextAlignmentCenter);
  text_layer_set_text(s_sync_text_layer, "Syncing…");
  layer_add_child(root, text_layer_get_layer(s_sync_text_layer));
}

static void prv_sync_window_unload(Window *window) {
  text_layer_destroy(s_sync_text_layer);
  window_destroy(s_sync_window);
  s_sync_window = NULL;
}

static void prv_push_sync_window(void) {
  s_sync_window = window_create();
  window_set_window_handlers(s_sync_window, (WindowHandlers){
    .load = prv_sync_window_load,
    .unload = prv_sync_window_unload,
  });
  window_stack_push(s_sync_window, true);
}

/*
 * The refresh wakeup that fired is gone, and only a committed plan schedules
 * the next one. A fallback refresh comes first, so a failed sync (phone away,
 * SYNC_ERROR, no answer) still leaves a future refresh; a commit replaces it.
 */
static void prv_refresh(void) {
  Plan plan;
  store_load_plan(&plan);
  const time_t refresh_time = plan_fallback_refresh_time(&plan, time(NULL), store_snooze_time());
  const WakeupId id = wakeup_schedule(refresh_time, PLAN_REFRESH_COOKIE, false);
  if (id < 0) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Fallback refresh at %ld refused: %ld", (long)refresh_time,
            (long)id);
  } else {
    // The main screen footer shows the next sync, and a snooze checks against it.
    store_set_refresh_time(refresh_time);
    APP_LOG(APP_LOG_LEVEL_INFO, "Fallback refresh wakeup %ld at %ld", (long)id,
            (long)refresh_time);
  }
  sync_start();
  // With the main screen open, its footer shows the sync bar at once.
  main_window_refresh();
}

static void prv_wakeup(WakeupId id, int32_t cookie) {
  if (cookie == PLAN_REFRESH_COOKIE) {
    prv_refresh();
  } else {
    prv_show_alarm(cookie);
    // A sync just before the ring kept the old plan (plan_must_hold): sync now.
    sync_start();
  }
}

static void prv_init(void) {
  sync_init(prv_sync_finished, prv_test_alarm);
  wakeup_service_subscribe(prv_wakeup);

  WakeupId id;
  int32_t cookie;
  const bool woken = launch_reason() == APP_LAUNCH_WAKEUP &&
                     wakeup_get_launch_event(&id, &cookie);
  if (woken && cookie == PLAN_REFRESH_COOKIE) {
    s_mode = MODE_REFRESH;
    prv_push_sync_window();
    prv_exit_later(REFRESH_EXIT_TIMEOUT_MS);
    prv_refresh();
    return;
  }
  sync_start();
  s_mode = MODE_USER;
  if (woken) {
    s_mode = MODE_ALARM;
    if (prv_show_alarm(cookie)) {
      return;
    }
    s_mode = MODE_USER;
  }
  main_window_push(prv_test_alarm);
}

int main(void) {
  prv_init();
  app_event_loop();
}
