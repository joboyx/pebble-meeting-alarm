#include "main_window.h"

#include "format.h"
#include "plan.h"
#include "store.h"
#include "sync.h"

#define FOOTER_HEIGHT 30

static Window *s_window;
static MenuLayer *s_menu_layer;
static TextLayer *s_footer_layer;
static TestAlarmHandler s_on_test_alarm;
static Plan s_plan;
// Indexes into s_plan.alarms of the meetings that have not started yet.
static uint8_t s_upcoming[PLAN_MAX_ALARMS];
static uint8_t s_upcoming_count;
static char s_footer_text[7 + STORE_ERROR_SIZE];

static void prv_load_status(void) {
  store_load_plan(&s_plan);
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
    char when[FORMAT_WHEN_SIZE];
    format_when(last_sync, now, when, sizeof(when));
    snprintf(s_footer_text, sizeof(s_footer_text), "Synced %s", when);
  } else {
    snprintf(s_footer_text, sizeof(s_footer_text), "Not synced yet");
  }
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
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));

  s_footer_layer = text_layer_create(
      GRect(0, bounds.size.h - FOOTER_HEIGHT, bounds.size.w, FOOTER_HEIGHT));
  text_layer_set_background_color(s_footer_layer, GColorBlack);
  text_layer_set_text_color(s_footer_layer, GColorWhite);
  text_layer_set_font(s_footer_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  text_layer_set_text_alignment(s_footer_layer, GTextAlignmentCenter);
  text_layer_set_text(s_footer_layer, s_footer_text);
  layer_add_child(root, text_layer_get_layer(s_footer_layer));
}

static void prv_window_unload(Window *window) {
  menu_layer_destroy(s_menu_layer);
  text_layer_destroy(s_footer_layer);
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
  menu_layer_reload_data(s_menu_layer);
  layer_mark_dirty(text_layer_get_layer(s_footer_layer));
}
