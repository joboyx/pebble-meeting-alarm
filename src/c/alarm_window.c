#include "alarm_window.h"

#include "format.h"
#include "ringer.h"

#define MARGIN 8

typedef enum {
  STATE_RINGING,
  STATE_MISSED,  // the ring limit passed with no dismiss
  STATE_DISMISSED,
} AlarmState;

static Window *s_window;
static TextLayer *s_title_layer;
static TextLayer *s_start_layer;
static TextLayer *s_hint_layer;
static Alarm s_alarm;
static AlarmState s_state;
static AlarmDismissedHandler s_on_dismissed;
static char s_start_text[7 + FORMAT_WHEN_SIZE];

static void prv_update_text(void) {
  char clock[FORMAT_WHEN_SIZE];
  format_clock(s_alarm.meeting_start, clock, sizeof(clock));
  snprintf(s_start_text, sizeof(s_start_text), "Starts %s", clock);
  text_layer_set_text(s_title_layer, s_alarm.title);
  text_layer_set_text(s_start_layer, s_start_text);
  switch (s_state) {
    case STATE_RINGING: text_layer_set_text(s_hint_layer, "Any button: dismiss"); break;
    case STATE_MISSED: text_layer_set_text(s_hint_layer, "Missed? Any button: close"); break;
    case STATE_DISMISSED: text_layer_set_text(s_hint_layer, "Dismissed"); break;
  }
}

static void prv_ring_timed_out(void) {
  s_state = STATE_MISSED;
  prv_update_text();
}

static void prv_on_input(void) {
  if (s_state == STATE_DISMISSED) {
    alarm_window_close();
    return;
  }
  ringer_stop();
  s_state = STATE_DISMISSED;
  prv_update_text();
  s_on_dismissed();
}

static void prv_click(ClickRecognizerRef recognizer, void *context) {
  prv_on_input();
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_BACK, prv_click);
  window_single_click_subscribe(BUTTON_ID_UP, prv_click);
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
  const int16_t hint_y = bounds.size.h - 32;
  const int16_t start_y = hint_y - 40;
  s_title_layer = prv_text_layer(root, GRect(MARGIN, 4, width, start_y - 8),
                                 FONT_KEY_GOTHIC_28_BOLD);
  s_start_layer = prv_text_layer(root, GRect(MARGIN, start_y, width, 34),
                                 FONT_KEY_GOTHIC_24_BOLD);
  s_hint_layer = prv_text_layer(root, GRect(MARGIN, hint_y, width, 28), FONT_KEY_GOTHIC_18);
  prv_update_text();
}

static void prv_window_unload(Window *window) {
  ringer_stop();
  text_layer_destroy(s_title_layer);
  text_layer_destroy(s_start_layer);
  text_layer_destroy(s_hint_layer);
  window_destroy(s_window);
  s_window = NULL;
}

void alarm_window_show(const Alarm *alarm, AlarmDismissedHandler on_dismissed) {
  s_alarm = *alarm;
  s_on_dismissed = on_dismissed;
  s_state = STATE_RINGING;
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
  ringer_start(prv_ring_timed_out);
}

void alarm_window_close(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
}
