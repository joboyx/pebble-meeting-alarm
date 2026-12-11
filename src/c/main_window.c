#include "main_window.h"

#include "format.h"
#include "plan.h"
#include "store.h"
#include "sync.h"
#include "vibration_window.h"

#define FOOTER_HEIGHT 30
#define OFF_MARGIN 12

static Window *s_window;
static MenuLayer *s_menu_layer;
static TextLayer *s_footer_layer;
static TextLayer *s_off_layer;
static TestAlarmHandler s_on_test_alarm;
// The click config that menu_layer_set_click_config_onto_window() set.
static ClickConfigProvider s_menu_click_config;
static Plan s_plan;
static bool s_enabled;
// Indexes into s_plan.alarms of the meetings that have not started yet.
static uint8_t s_upcoming[PLAN_MAX_ALARMS];
static uint8_t s_upcoming_count;
static char s_footer_text[16 + 2 * FORMAT_WHEN_SIZE + STORE_ERROR_SIZE];

static void prv_load_status(void) {
  store_load_plan(&s_plan);
  AlarmSettings settings;
  store_load_settings(&settings);
  s_enabled = settings.enabled;
  const time_t now = time(NULL);
  s_upcoming_count = 0;
  for (uint8_t i = 0; i < s_plan.count; i++) {
    if (s_plan.alarms[i].meeting_start > now) {
      s_upcoming[s_upcoming_count++] = i;
    }
  }

  char error[STORE_ERROR_SIZE];
  store_get_error(error, sizeof(error));
  const time_t last_sync = store_last_sync();
  if (sync_is_running()) {
    snprintf(s_footer_text, sizeof(s_footer_text), "Syncing…");
  } else if (error[0]) {
    snprintf(s_footer_text, sizeof(s_footer_text), "%s", error);
  } else if (last_sync) {
    char synced[FORMAT_WHEN_SIZE];
    format_when(last_sync, now, synced, sizeof(synced));
    if (s_plan.refresh_time > now) {
      char next[FORMAT_WHEN_SIZE];
      format_when(s_plan.refresh_time, now, next, sizeof(next));
      snprintf(s_footer_text, sizeof(s_footer_text), "Synced %s · next %s", synced, next);
    } else {
      snprintf(s_footer_text, sizeof(s_footer_text), "Synced %s", synced);
    }
  } else {
    snprintf(s_footer_text, sizeof(s_footer_text), "Not synced yet");
  }
}

/*
 * Shows the list or the off text, and picks the footer font: the larger one
 * when the text fits the width, else the smaller one ("Synced 8:37 PM ·
 * next 9:00 PM" is wider than 200 px in GOTHIC_18_BOLD).
 */
static void prv_apply_status(void) {
  layer_set_hidden(menu_layer_get_layer(s_menu_layer), !s_enabled);
  layer_set_hidden(text_layer_get_layer(s_footer_layer), !s_enabled);
  layer_set_hidden(text_layer_get_layer(s_off_layer), s_enabled);

  const GRect frame = layer_get_frame(text_layer_get_layer(s_footer_layer));
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  const GSize size = graphics_text_layout_get_content_size(
      s_footer_text, font, GRect(0, 0, 1000, FOOTER_HEIGHT), GTextOverflowModeWordWrap,
      GTextAlignmentLeft);
  if (size.w > frame.size.w - 4) {
    font = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  }
  text_layer_set_font(s_footer_layer, font);
  text_layer_set_text(s_footer_layer, s_footer_text);
}

static uint16_t prv_num_rows(MenuLayer *menu_layer, uint16_t section, void *context) {
  // An empty plan still shows one row with the "No meetings planned" text.
  return s_upcoming_count ? s_upcoming_count : 1;
}

static int16_t prv_header_height(MenuLayer *menu_layer, uint16_t section, void *context) {
  return MENU_CELL_BASIC_HEADER_HEIGHT;
}

static void prv_draw_header(GContext *ctx, const Layer *cell, uint16_t section, void *context) {
  menu_cell_basic_header_draw(ctx, cell, "Meeting alarms");
}

static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (!s_upcoming_count) {
    menu_cell_basic_draw(ctx, cell, "No meetings planned", NULL, NULL);
    return;
  }
  const Alarm *alarm = &s_plan.alarms[s_upcoming[index->row]];
  char when[FORMAT_WHEN_SIZE];
  format_when(alarm->meeting_start, time(NULL), when, sizeof(when));
  menu_cell_basic_draw(ctx, cell, alarm->title, when, NULL);
}

static void prv_select_long(MenuLayer *menu_layer, MenuIndex *index, void *context) {
  s_on_test_alarm();
}

static void prv_down_long(ClickRecognizerRef recognizer, void *context) {
  vibration_window_push();
}

/*
 * The menu layer's own buttons (scroll, Select, Select long press), plus a
 * long press of Down for the Vibrations screen. A long-press handler turns off
 * Down's hold-to-repeat scroll; a short press still scrolls.
 */
static void prv_click_config(void *context) {
  s_menu_click_config(context);
  window_long_click_subscribe(BUTTON_ID_DOWN, 0, prv_down_long, NULL);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  prv_load_status();

  s_menu_layer = menu_layer_create(GRect(0, 0, bounds.size.w, bounds.size.h - FOOTER_HEIGHT));
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks){
    .get_num_rows = prv_num_rows,
    .get_header_height = prv_header_height,
    .draw_header = prv_draw_header,
    .draw_row = prv_draw_row,
    .select_long_click = prv_select_long,
  });
  menu_layer_set_highlight_colors(s_menu_layer, GColorOrange, GColorBlack);
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  s_menu_click_config = window_get_click_config_provider(window);
  window_set_click_config_provider_with_context(window, prv_click_config,
                                                window_get_click_config_context(window));
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));

  s_footer_layer = text_layer_create(
      GRect(0, bounds.size.h - FOOTER_HEIGHT, bounds.size.w, FOOTER_HEIGHT));
  text_layer_set_background_color(s_footer_layer, GColorBlack);
  text_layer_set_text_color(s_footer_layer, GColorWhite);
  text_layer_set_text_alignment(s_footer_layer, GTextAlignmentCenter);
  layer_add_child(root, text_layer_get_layer(s_footer_layer));

  s_off_layer = text_layer_create(GRect(OFF_MARGIN, bounds.size.h / 2 - 56,
                                        bounds.size.w - 2 * OFF_MARGIN, 112));
  text_layer_set_font(s_off_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_off_layer, GTextAlignmentCenter);
  text_layer_set_text(s_off_layer, "Meeting alarms are off. Turn them on in the Pebble app.");
  layer_add_child(root, text_layer_get_layer(s_off_layer));

  prv_apply_status();
}

static void prv_window_unload(Window *window) {
  menu_layer_destroy(s_menu_layer);
  text_layer_destroy(s_footer_layer);
  text_layer_destroy(s_off_layer);
  window_destroy(s_window);
  s_window = NULL;
}

void main_window_push(TestAlarmHandler on_test_alarm) {
  s_on_test_alarm = on_test_alarm;
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
}

void main_window_refresh(void) {
  if (!s_window) {
    return;
  }
  prv_load_status();
  prv_apply_status();
  menu_layer_reload_data(s_menu_layer);
}
