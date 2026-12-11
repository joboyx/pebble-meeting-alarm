#include "alarm_window.h"

#include "format.h"
#include "pattern.h"
#include "ringer.h"
#include "store.h"

#define MARGIN 8
// Two lines of each font, so a long hint or test line wraps instead of cutting.
#define HINT_HEIGHT 44
#define INFO_HEIGHT 56

typedef enum {
  STATE_RINGING,
  STATE_MISSED,  // the ring limit passed with no dismiss
  STATE_DISMISSED,
  STATE_SNOOZED,
} AlarmState;

static Window *s_window;
static TextLayer *s_title_layer;
static TextLayer *s_info_layer;
static TextLayer *s_hint_layer;
static Alarm s_alarm;
static bool s_test;
static AlarmSettings s_settings;
static AlarmState s_state;
// The time Up snoozes to; 0 when Up dismisses like the other buttons.
static time_t s_snooze_time;
static bool s_snooze_refused;
static AlarmDismissedHandler s_on_dismissed;
static AlarmSnoozeHandler s_on_snooze;
static char s_info_text[64];
static char s_hint_text[64];

static void prv_duration_text(int32_t seconds, char *buffer, size_t size) {
  if (seconds < 60) {
    snprintf(buffer, size, "%ld s", (long)seconds);
  } else {
    snprintf(buffer, size, "%ld min", (long)(seconds / 60));
  }
}

static void prv_update_text(void) {
  if (s_test) {
    char limit[16];
    prv_duration_text(s_settings.ring_s, limit, sizeof(limit));
    snprintf(s_info_text, sizeof(s_info_text), "Vibration: %s · up to %s",
             pattern_get(s_settings.pattern)->name, limit);
  } else {
    char clock[FORMAT_WHEN_SIZE];
    format_clock(s_alarm.meeting_start, clock, sizeof(clock));
    snprintf(s_info_text, sizeof(s_info_text), "Starts %s", clock);
  }
  char snooze_clock[FORMAT_WHEN_SIZE];
  format_clock(s_snooze_time, snooze_clock, sizeof(snooze_clock));
  switch (s_state) {
    case STATE_RINGING:
      if (s_snooze_refused) {
        snprintf(s_hint_text, sizeof(s_hint_text), "Can't snooze: another alarm is due");
      } else if (s_snooze_time) {
        snprintf(s_hint_text, sizeof(s_hint_text), "Up: snooze to %s\nOther buttons: dismiss",
                 snooze_clock);
      } else {
        snprintf(s_hint_text, sizeof(s_hint_text), "Any button: dismiss");
      }
      break;
    case STATE_MISSED: snprintf(s_hint_text, sizeof(s_hint_text), "Missed? Any button: close"); break;
    case STATE_DISMISSED: snprintf(s_hint_text, sizeof(s_hint_text), "Dismissed"); break;
    case STATE_SNOOZED:
      snprintf(s_hint_text, sizeof(s_hint_text), "Snoozed to %s", snooze_clock);
      break;
  }
  text_layer_set_text(s_title_layer, s_alarm.title);
  text_layer_set_text(s_info_layer, s_info_text);
  text_layer_set_text(s_hint_layer, s_hint_text);
}

static void prv_ring_timed_out(void) {
  s_state = STATE_MISSED;
  prv_update_text();
}

static void prv_stop(AlarmState state) {
  ringer_stop();
  s_state = state;
  prv_update_text();
  s_on_dismissed();
}

static void prv_on_input(void) {
  if (s_state == STATE_DISMISSED || s_state == STATE_SNOOZED) {
    alarm_window_close();
    return;
  }
  prv_stop(STATE_DISMISSED);
}

static void prv_click(ClickRecognizerRef recognizer, void *context) {
  prv_on_input();
}

static void prv_up_click(ClickRecognizerRef recognizer, void *context) {
  if (s_state != STATE_RINGING || !s_snooze_time || s_snooze_refused) {
    prv_on_input();
    return;
  }
  switch (s_on_snooze()) {
    case PLAN_SNOOZE_OK: prv_stop(STATE_SNOOZED); break;
    case PLAN_SNOOZE_REFUSED:
      s_snooze_refused = true;
      prv_update_text();
      break;
    case PLAN_SNOOZE_NONE: prv_on_input(); break;
  }
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_BACK, prv_click);
  window_single_click_subscribe(BUTTON_ID_UP, prv_up_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_click);
}

static TextLayer *prv_text_layer(Layer *root, GRect frame, const char *font_key) {
  TextLayer *layer = text_layer_create(frame);
  text_layer_set_background_color(layer, GColorClear);
  text_layer_set_text_color(layer, GColorBlack);
  text_layer_set_font(layer, fonts_get_system_font(font_key));
  text_layer_set_overflow_mode(layer, GTextOverflowModeTrailingEllipsis);
  layer_add_child(root, text_layer_get_layer(layer));
  return layer;
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  const int16_t width = bounds.size.w - 2 * MARGIN;
  const int16_t hint_y = bounds.size.h - HINT_HEIGHT - 2;
  const int16_t info_y = hint_y - INFO_HEIGHT;
  s_title_layer = prv_text_layer(root, GRect(MARGIN, 4, width, info_y - 8),
                                 FONT_KEY_GOTHIC_28_BOLD);
  s_info_layer = prv_text_layer(root, GRect(MARGIN, info_y, width, INFO_HEIGHT),
                                FONT_KEY_GOTHIC_24_BOLD);
  s_hint_layer = prv_text_layer(root, GRect(MARGIN, hint_y, width, HINT_HEIGHT),
                                FONT_KEY_GOTHIC_18);
  prv_update_text();
}

static void prv_window_unload(Window *window) {
  ringer_stop();
  text_layer_destroy(s_title_layer);
  text_layer_destroy(s_info_layer);
  text_layer_destroy(s_hint_layer);
  window_destroy(s_window);
  s_window = NULL;
}

void alarm_window_show(const Alarm *alarm, bool test, AlarmDismissedHandler on_dismissed,
                       AlarmSnoozeHandler on_snooze) {
  s_alarm = *alarm;
  s_test = test;
  s_on_dismissed = on_dismissed;
  s_on_snooze = on_snooze;
  store_load_settings(&s_settings);
  s_state = STATE_RINGING;
  s_snooze_time = s_settings.snooze ? plan_snooze_time(alarm, time(NULL)) : 0;
  s_snooze_refused = false;
  if (s_window) {
    prv_update_text();
  } else {
    s_window = window_create();
    window_set_background_color(s_window, GColorOrange);
    window_set_click_config_provider(s_window, prv_click_config);
    window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_window_load,
      .unload = prv_window_unload,
    });
    window_stack_push(s_window, true);
  }
  ringer_start(&s_settings, prv_ring_timed_out);
}

void alarm_window_close(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
}
