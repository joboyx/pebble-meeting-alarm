#include "main_window.h"

#include "draw.h"
#include "format.h"
#include "layout.h"
#include "plan.h"
#include "store.h"
#include "sync.h"
#include "theme.h"
#include "ui_logic.h"
#include "vibration_window.h"

#define FOOTER_HEIGHT LAYOUT_FOOTER_HEIGHT(18)
// Height of the footer's line of text, from the top of the bar.
#define FOOTER_LINE_HEIGHT 18
#if defined(PBL_ROUND)
// The widest text beside the mark that the curve at the bottom of the screen does not cut.
#define FOOTER_TEXT_MAX_WIDTH 142
#define FOOTER_MARK_WIDTH 20
#endif
#define HEADER_HEIGHT 18
#define ROW_HEIGHT 62
// A row above or below the selected one on a round screen: start time and title.
#define SIDE_ROW_HEIGHT 42
// Left edge of the row text, right of the bell.
#define ROW_TEXT_X 26
#define MARGIN 8
// The moving sync bar: its height, length, step and frame time.
#define SYNC_BAR_HEIGHT 2
#define SYNC_BAR_LENGTH 46
#define SYNC_BAR_STEP 4
#define SYNC_BAR_FRAME_MS 50
#define SECTION_LABEL_SIZE 24

static Window *s_window;
static StatusBarLayer *s_status_bar;
static MenuLayer *s_menu_layer;
static Layer *s_message_layer;
static Layer *s_footer_layer;
static TestAlarmHandler s_on_test_alarm;
// The click config that menu_layer_set_click_config_onto_window() set.
static ClickConfigProvider s_menu_click_config;
static Plan s_plan;
static bool s_enabled;
// Indexes into s_plan.alarms of the meetings that have not started yet.
static uint8_t s_upcoming[PLAN_MAX_ALARMS];
static uint8_t s_upcoming_count;
// Day sections of the list: first row of each, then s_upcoming_count.
static uint8_t s_section_starts[UI_MAX_SECTIONS + 1];
static uint8_t s_section_count;
static char s_section_labels[UI_MAX_SECTIONS][SECTION_LABEL_SIZE];
static char s_footer_text[16 + FORMAT_WHEN_SIZE + STORE_ERROR_SIZE];
static bool s_footer_error;
static bool s_footer_synced;
static char s_next_text[48 + FORMAT_WHEN_SIZE];
static AppTimer *s_sync_bar_timer;
static int16_t s_sync_bar_x;

static void prv_load_sections(time_t now) {
  // localtime() returns one shared struct, so copy today's fields first.
  const struct tm *local = localtime(&now);
  const int today_year = local->tm_year;
  const int today_yday = local->tm_yday;
  int32_t offsets[PLAN_MAX_ALARMS];
  int wdays[PLAN_MAX_ALARMS];
  for (uint8_t i = 0; i < s_upcoming_count; i++) {
    const time_t start = s_plan.alarms[s_upcoming[i]].meeting_start;
    local = localtime(&start);
    offsets[i] = ui_day_offset(local->tm_year, local->tm_yday, today_year, today_yday);
    wdays[i] = local->tm_wday;
  }
  s_section_count = ui_group_days(offsets, s_upcoming_count, s_section_starts, UI_MAX_SECTIONS);
  for (uint8_t s = 0; s < s_section_count; s++) {
    const uint8_t row = s_section_starts[s];
    ui_day_label(offsets[row], wdays[row], s_section_labels[s], SECTION_LABEL_SIZE);
  }
}

static void prv_load_status(void) {
  store_load_plan(&s_plan);
  AlarmSettings settings;
  store_load_settings(&settings);
  s_enabled = settings.enabled;
  const time_t now = time(NULL);
  s_upcoming_count = 0;
  for (uint8_t i = 0; i < s_plan.count; i++) {
    if (!s_plan.alarms[i].is_end && s_plan.alarms[i].meeting_start > now) {
      s_upcoming[s_upcoming_count++] = i;
    }
  }
  prv_load_sections(now);

  s_next_text[0] = '\0';
  if (s_plan.refresh_time > now) {
    char next[FORMAT_WHEN_SIZE];
    format_when(s_plan.refresh_time, now, next, sizeof(next));
    snprintf(s_next_text, sizeof(s_next_text), "Next check with your calendar at %s", next);
  }

  char error[STORE_ERROR_SIZE];
  store_get_error(error, sizeof(error));
  const time_t last_sync = store_last_sync();
  s_footer_error = false;
  s_footer_synced = false;
  if (sync_is_running()) {
    snprintf(s_footer_text, sizeof(s_footer_text), "Syncing with phone…");
  } else if (error[0]) {
    snprintf(s_footer_text, sizeof(s_footer_text), "%s", error);
    s_footer_error = true;
  } else if (last_sync) {
    char synced[FORMAT_WHEN_SIZE];
    format_when(last_sync, now, synced, sizeof(synced));
    snprintf(s_footer_text, sizeof(s_footer_text), "Synced %s", synced);
    s_footer_synced = true;
  } else {
    snprintf(s_footer_text, sizeof(s_footer_text), "Not synced yet");
  }
}

static void prv_sync_bar_step(void *context) {
  s_sync_bar_timer = NULL;
  if (!s_window || !sync_is_running()) {
    return;
  }
  const int16_t width = layer_get_bounds(s_footer_layer).size.w;
  s_sync_bar_x += SYNC_BAR_STEP;
  if (s_sync_bar_x > width) {
    s_sync_bar_x = -SYNC_BAR_LENGTH;
  }
  layer_mark_dirty(s_footer_layer);
  s_sync_bar_timer = app_timer_register(SYNC_BAR_FRAME_MS, prv_sync_bar_step, NULL);
}

// Shows the list, the empty state or the off screen, and runs the sync bar while a sync runs.
static void prv_apply_status(void) {
  const bool list = s_enabled && s_upcoming_count;
  layer_set_hidden(menu_layer_get_layer(s_menu_layer), !list);
  layer_set_hidden(s_message_layer, list);
  layer_set_hidden(s_footer_layer, !s_enabled);
  layer_mark_dirty(s_message_layer);
  layer_mark_dirty(s_footer_layer);
  if (sync_is_running() && !s_sync_bar_timer) {
    s_sync_bar_timer = app_timer_register(SYNC_BAR_FRAME_MS, prv_sync_bar_step, NULL);
  }
}

/*
 * The footer: the sync state on a SURFACE bar. The layer is SYNC_BAR_HEIGHT
 * taller than the bar; while a sync runs, the moving bar slides along that
 * top strip, else the list shows through it.
 */
static void prv_footer_update(Layer *layer, GContext *ctx) {
  const GRect full = layer_get_bounds(layer);
  const GRect bounds = GRect(0, SYNC_BAR_HEIGHT, full.size.w, full.size.h - SYNC_BAR_HEIGHT);
  graphics_context_set_fill_color(ctx, THEME_SURFACE);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  const GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
#if defined(PBL_ROUND)
  // Centres the mark and the text together; a longer text ends in an ellipsis before the edge.
  const GSize text = graphics_text_layout_get_content_size(
      s_footer_text, font, GRect(0, 0, FOOTER_TEXT_MAX_WIDTH, FOOTER_LINE_HEIGHT),
      GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  const int16_t left = (bounds.size.w - text.w - FOOTER_MARK_WIDTH) / 2;
#else
  const int16_t left = 0;
#endif
  int16_t text_x = PBL_IF_ROUND_ELSE(left, MARGIN);
  GTextAlignment align = GTextAlignmentLeft;
  if (sync_is_running()) {
    graphics_context_set_fill_color(ctx, THEME_LINE);
    graphics_fill_rect(ctx, GRect(0, 0, full.size.w, SYNC_BAR_HEIGHT), 0, GCornerNone);
    graphics_context_set_fill_color(ctx, THEME_INFO);
    graphics_fill_rect(ctx, GRect(s_sync_bar_x, 0, SYNC_BAR_LENGTH, SYNC_BAR_HEIGHT), 0,
                       GCornerNone);
    text_x = 0;
    align = GTextAlignmentCenter;
  } else if (s_footer_synced) {
    draw_check(ctx, GPoint(left + 11, bounds.origin.y + FOOTER_LINE_HEIGHT / 2), 9, THEME_OK, 2);
    text_x = left + 20;
  } else if (s_footer_error) {
    graphics_context_set_text_color(ctx, THEME_WARN);
    graphics_draw_text(ctx, "!", font, GRect(left, bounds.origin.y - 1, 18, FOOTER_LINE_HEIGHT),
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
    text_x = left + 18;
  }
  const bool plain = !s_footer_synced && !s_footer_error && !sync_is_running();
  graphics_context_set_text_color(ctx, plain ? THEME_TEXT_DIM : THEME_TEXT);
  const int16_t right = align == GTextAlignmentCenter ? 0 : PBL_IF_ROUND_ELSE(left, MARGIN / 2);
  graphics_draw_text(ctx, s_footer_text, font,
                     GRect(text_x, bounds.origin.y - 1, bounds.size.w - text_x - right,
                           FOOTER_LINE_HEIGHT),
                     GTextOverflowModeTrailingEllipsis, align, NULL);
}

/*
 * The off screen and the empty state: an icon in a disc, one line, and help
 * text. The layer covers the whole screen; the status bar and the footer draw
 * over it.
 */
static void prv_message_update(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const int16_t w = bounds.size.w;
  const GPoint icon = GPoint(w / 2, 78);
  graphics_context_set_fill_color(ctx, THEME_BG);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  const char *line;
  const char *help;
  if (!s_enabled) {
    graphics_context_set_fill_color(ctx, THEME_LINE);
    graphics_fill_circle(ctx, icon, 30);
    draw_bell(ctx, GPoint(icon.x, icon.y + 1), 32, THEME_TEXT_DIM);
    draw_slash(ctx, icon, 34, THEME_TEXT, THEME_LINE);
    line = "Alarms are off";
    help = "Turn them on in the Pebble app settings";
    graphics_context_set_fill_color(ctx, THEME_LINE);
    graphics_fill_rect(ctx, GRect(0, bounds.size.h - LAYOUT_HINT_FROM_BOTTOM - 2, w, 1), 0,
                       GCornerNone);
    graphics_context_set_text_color(ctx, THEME_TEXT_DIM);
    graphics_draw_text(ctx, "Hold Down: vibrations", fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                       GRect(0, bounds.size.h - LAYOUT_HINT_FROM_BOTTOM, w, 18),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  } else {
    graphics_context_set_fill_color(ctx, THEME_ACCENT);
    graphics_fill_circle(ctx, icon, 30);
    draw_calendar(ctx, GPoint(icon.x, icon.y + 2), 30, THEME_ON_ACCENT, THEME_ACCENT);
    draw_check(ctx, GPoint(icon.x, icon.y + 6), 12, THEME_ON_ACCENT, 3);
    line = "No meetings ahead";
    help = s_next_text;
  }
  graphics_context_set_text_color(ctx, THEME_TEXT);
  graphics_draw_text(ctx, line, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(4, 118, w - 8, 30), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, THEME_TEXT_DIM);
  graphics_draw_text(ctx, help, fonts_get_system_font(FONT_KEY_GOTHIC_18), GRect(26, 146, w - 52, 60),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static uint16_t prv_num_sections(MenuLayer *menu_layer, void *context) {
  // An empty plan keeps one hidden row, so Select long press still reaches the menu.
  return s_section_count ? s_section_count : 1;
}

static uint16_t prv_num_rows(MenuLayer *menu_layer, uint16_t section, void *context) {
  if (!s_section_count) {
    return 1;
  }
  return s_section_starts[section + 1] - s_section_starts[section];
}

static int16_t prv_header_height(MenuLayer *menu_layer, uint16_t section, void *context) {
  return s_section_count ? HEADER_HEIGHT : 0;
}

static int16_t prv_cell_height(MenuLayer *menu_layer, MenuIndex *index, void *context) {
#if defined(PBL_ROUND)
  if (!menu_layer_is_index_selected(menu_layer, index)) {
    return SIDE_ROW_HEIGHT;
  }
#endif
  return ROW_HEIGHT;
}

static void prv_draw_header(GContext *ctx, const Layer *cell, uint16_t section, void *context) {
  if (section >= s_section_count) {
    return;
  }
  const GRect bounds = layer_get_bounds(cell);
  graphics_context_set_fill_color(ctx, THEME_BG);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_text_color(ctx, THEME_ACCENT);
  graphics_draw_text(ctx, s_section_labels[section], fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD),
                     GRect(MARGIN, -1, bounds.size.w - 2 * MARGIN, 16),
                     GTextOverflowModeTrailingEllipsis,
                     PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft), NULL);
  graphics_context_set_fill_color(ctx, THEME_LINE);
  graphics_fill_rect(ctx, GRect(MARGIN, bounds.size.h - 1, bounds.size.w - 2 * MARGIN, 1), 0,
                     GCornerNone);
}

#if defined(PBL_ROUND)
/*
 * A meeting above or below the selected one: the start time and the title,
 * centred, so the edge of the screen cuts neither.
 */
static void prv_draw_side_row(GContext *ctx, GRect bounds, const Alarm *alarm) {
  const int16_t w = bounds.size.w - 2 * LAYOUT_SIDE_ROW_INSET;
  char start[FORMAT_WHEN_SIZE];
  format_clock(alarm->meeting_start, start, sizeof(start));
  graphics_context_set_text_color(ctx, THEME_TEXT);
  graphics_draw_text(ctx, start, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(LAYOUT_SIDE_ROW_INSET, -2, w, 22), GTextOverflowModeFill,
                     GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, THEME_TEXT_DIM);
  graphics_draw_text(ctx, alarm->title, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                     GRect(LAYOUT_SIDE_ROW_INSET, 16, w, 22), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
  graphics_context_set_fill_color(ctx, THEME_LINE);
  graphics_fill_rect(ctx, GRect(LAYOUT_SIDE_ROW_INSET, bounds.size.h - 1, w, 1), 0, GCornerNone);
}
#endif

/*
 * One meeting: the bell, the start time in LECO numerals with a countdown
 * pill within 24 h, the title, and when the alarm rings.
 */
static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (!s_section_count) {
    return;
  }
  const Alarm *alarm = &s_plan.alarms[s_upcoming[s_section_starts[index->section] + index->row]];
  const GRect bounds = layer_get_bounds(cell);
  const bool selected = menu_cell_layer_is_highlighted(cell);
#if defined(PBL_ROUND)
  if (bounds.size.h < ROW_HEIGHT) {
    prv_draw_side_row(ctx, bounds, alarm);
    return;
  }
#endif
  const int16_t w = bounds.size.w - LAYOUT_ROW_INSET;
  const int16_t text_x = LAYOUT_ROW_INSET + ROW_TEXT_X;
  const GColor ink = selected ? THEME_ON_ACCENT : THEME_TEXT;
  const GColor dim = selected ? THEME_ON_ACCENT : THEME_TEXT_DIM;
  const time_t now = time(NULL);

  draw_bell(ctx, GPoint(LAYOUT_ROW_INSET + 13, 18), 13, selected ? THEME_ON_ACCENT : THEME_ACCENT);

  char digits[FORMAT_WHEN_SIZE];
  char suffix[3];
  draw_clock_parts(alarm->meeting_start, digits, suffix);
  const GFont leco = fonts_get_system_font(FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM);
  const GFont small_bold = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  const GSize num = graphics_text_layout_get_content_size(
      digits, leco, GRect(0, 0, w, 40), GTextOverflowModeFill, GTextAlignmentLeft);
  graphics_context_set_text_color(ctx, ink);
  graphics_draw_text(ctx, digits, leco, GRect(text_x, 0, num.w + 4, 32),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  if (suffix[0]) {
    graphics_draw_text(ctx, suffix, small_bold, GRect(text_x + num.w + 3, 11, 30, 18),
                       GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  }

  char countdown[UI_TEXT_SIZE];
  if (ui_countdown_text(alarm->meeting_start - now, countdown, sizeof(countdown))) {
    const GSize text = graphics_text_layout_get_content_size(
        countdown, small_bold, GRect(0, 0, w, 20), GTextOverflowModeFill, GTextAlignmentLeft);
    const int16_t pill_w = text.w + 12;
    const GRect pill = GRect(w - 6 - pill_w, 8, pill_w, 17);
    graphics_context_set_fill_color(ctx, selected ? THEME_BG : THEME_LINE);
    graphics_fill_rect(ctx, pill, 8, GCornersAll);
    graphics_context_set_text_color(ctx, THEME_TEXT);
    graphics_draw_text(ctx, countdown, small_bold, GRect(pill.origin.x, pill.origin.y - 2,
                                                         pill.size.w, pill.size.h),
                       GTextOverflowModeFill, GTextAlignmentCenter, NULL);
  }

  graphics_context_set_text_color(ctx, ink);
  graphics_draw_text(ctx, alarm->title, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(text_x, 25, w - text_x - 6, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char alarm_digits[FORMAT_WHEN_SIZE];
  char alarm_suffix[3];
  draw_clock_parts(alarm->alarm_time, alarm_digits, alarm_suffix);
  char line[UI_TEXT_SIZE];
  ui_alarm_line(alarm_digits, alarm->meeting_start - alarm->alarm_time, line, sizeof(line));
  graphics_context_set_text_color(ctx, dim);
  graphics_draw_text(ctx, line, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(text_x, 43, w - text_x - 6, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  if (!selected) {
    graphics_context_set_fill_color(ctx, THEME_LINE);
    graphics_fill_rect(ctx, GRect(text_x, bounds.size.h - 1, w - text_x, 1), 0,
                       GCornerNone);
  }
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

// Each minute: drops meetings that started and keeps the countdowns true.
static void prv_minute_tick(struct tm *tick_time, TimeUnits changed) {
  main_window_refresh();
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  prv_load_status();

  s_message_layer = layer_create(bounds);
  layer_set_update_proc(s_message_layer, prv_message_update);
  layer_add_child(root, s_message_layer);

  s_menu_layer = menu_layer_create(layout_list_frame(bounds, FOOTER_HEIGHT));
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks){
    .get_num_sections = prv_num_sections,
    .get_num_rows = prv_num_rows,
    .get_header_height = prv_header_height,
    .get_cell_height = prv_cell_height,
    .draw_header = prv_draw_header,
    .draw_row = prv_draw_row,
    .select_long_click = prv_select_long,
  });
  menu_layer_set_normal_colors(s_menu_layer, THEME_BG, THEME_TEXT);
  menu_layer_set_highlight_colors(s_menu_layer, THEME_ACCENT, THEME_ON_ACCENT);
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  s_menu_click_config = window_get_click_config_provider(window);
  window_set_click_config_provider_with_context(window, prv_click_config,
                                                window_get_click_config_context(window));
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));

  s_footer_layer = layer_create(GRect(0, bounds.size.h - FOOTER_HEIGHT - SYNC_BAR_HEIGHT,
                                      bounds.size.w, FOOTER_HEIGHT + SYNC_BAR_HEIGHT));
  layer_set_update_proc(s_footer_layer, prv_footer_update);
  layer_add_child(root, s_footer_layer);

  s_status_bar = status_bar_layer_create();
  status_bar_layer_set_colors(s_status_bar, THEME_BG, THEME_TEXT);
  layer_add_child(root, status_bar_layer_get_layer(s_status_bar));

  s_sync_bar_x = -SYNC_BAR_LENGTH;
  prv_apply_status();
  tick_timer_service_subscribe(MINUTE_UNIT, prv_minute_tick);
}

static void prv_window_unload(Window *window) {
  tick_timer_service_unsubscribe();
  if (s_sync_bar_timer) {
    app_timer_cancel(s_sync_bar_timer);
    s_sync_bar_timer = NULL;
  }
  menu_layer_destroy(s_menu_layer);
  layer_destroy(s_message_layer);
  layer_destroy(s_footer_layer);
  status_bar_layer_destroy(s_status_bar);
  window_destroy(s_window);
  s_window = NULL;
}

void main_window_push(TestAlarmHandler on_test_alarm) {
  s_on_test_alarm = on_test_alarm;
  s_window = window_create();
  window_set_background_color(s_window, THEME_BG);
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
