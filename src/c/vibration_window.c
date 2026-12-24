#include "vibration_window.h"

#include "draw.h"
#include "layout.h"
#include "pattern.h"
#include "ringer.h"
#include "store.h"
#include "sync.h"
#include "theme.h"
#include "ui_logic.h"

#define HEADER_HEIGHT 38
#define ROW_HEIGHT 44
#define FOOTER_HEIGHT LAYOUT_FOOTER_HEIGHT(30)
#define MARGIN 8
// The rhythm bar of a row: top and height.
#define BAR_Y 26
#define BAR_HEIGHT 9

static Window *s_window;
static StatusBarLayer *s_status_bar;
static MenuLayer *s_menu_layer;
static TextLayer *s_status_layer;
// The pattern the alarm uses, as stored on the watch.
static int32_t s_in_use;
// The pattern sent to the phone and not ACKed yet; -1 when none.
static int32_t s_pending = -1;
static char s_status_text[48];
// Blocks of the row being drawn; static to keep the menu's draw stack small.
static UiSpan s_spans[UI_MAX_SPANS];

/*
 * Shows the status line under the list. It stays hidden until the first
 * pick, so the list has the whole screen until then. The smaller font is used
 * when the text is wider than the screen, and always on a round screen.
 */
static void prv_show_status(void) {
  const GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  layer_set_frame(menu_layer_get_layer(s_menu_layer), layout_list_frame(bounds, FOOTER_HEIGHT));
#if defined(PBL_ROUND)
  // The bottom of a round screen has room for the smaller font only.
  const GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
#else
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  const GSize size = graphics_text_layout_get_content_size(
      s_status_text, font, GRect(0, 0, 1000, FOOTER_HEIGHT), GTextOverflowModeWordWrap,
      GTextAlignmentLeft);
  if (size.w > bounds.size.w - 4) {
    font = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  }
#endif
  text_layer_set_font(s_status_layer, font);
  text_layer_set_text(s_status_layer, s_status_text);
  layer_set_hidden(text_layer_get_layer(s_status_layer), false);
  menu_layer_reload_data(s_menu_layer);
}

static void prv_pick_done(int32_t pattern, bool saved) {
  if (!s_window) {
    // The user left the screen before the phone answered.
    return;
  }
  s_pending = -1;
  if (saved) {
    s_in_use = pattern;
    snprintf(s_status_text, sizeof(s_status_text), "Using %s", pattern_get(pattern)->name);
  } else {
    snprintf(s_status_text, sizeof(s_status_text), "Not saved: phone not connected");
  }
  prv_show_status();
}

static uint16_t prv_num_rows(MenuLayer *menu_layer, uint16_t section, void *context) {
  return pattern_count();
}

static int16_t prv_header_height(MenuLayer *menu_layer, uint16_t section, void *context) {
  return HEADER_HEIGHT;
}

static int16_t prv_cell_height(MenuLayer *menu_layer, MenuIndex *index, void *context) {
  return ROW_HEIGHT;
}

static void prv_draw_header(GContext *ctx, const Layer *cell, uint16_t section, void *context) {
  const int16_t width = layer_get_bounds(cell).size.w - 2 * MARGIN;
  const GTextAlignment align = PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft);
  graphics_context_set_text_color(ctx, THEME_TEXT);
  graphics_draw_text(ctx, "Vibrations", fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(MARGIN, 0, width, 22), GTextOverflowModeTrailingEllipsis,
                     align, NULL);
  graphics_context_set_text_color(ctx, THEME_TEXT_DIM);
  graphics_draw_text(ctx, "Select: feel · Hold Select: use",
                     fonts_get_system_font(FONT_KEY_GOTHIC_14), GRect(MARGIN, 19, width, 18),
                     GTextOverflowModeTrailingEllipsis, align, NULL);
}

/*
 * One pattern: a check mark when it is in use, the name, the length of one
 * round (or "Saving…" while the phone answers), and its rhythm bar.
 */
static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  const int32_t id = index->row;
  const Pattern *pattern = pattern_get(id);
  const GRect bounds = layer_get_bounds(cell);
  const int16_t w = bounds.size.w;
  const bool selected = menu_cell_layer_is_highlighted(cell);
  const GColor ink = selected ? THEME_ON_ACCENT : THEME_TEXT;
  const GColor dim = selected ? THEME_ON_ACCENT : THEME_TEXT_DIM;

#if defined(PBL_ROUND)
  const int16_t margin = selected ? MARGIN + LAYOUT_ROW_INSET : LAYOUT_SIDE_ROW_INSET;
#else
  const int16_t margin = MARGIN;
#endif
  int16_t name_x = margin;
  if (id == s_in_use) {
    draw_check(ctx, GPoint(margin + 6, 12), 10, ink, 3);
    name_x = margin + 16;
  }
  graphics_context_set_text_color(ctx, ink);
  graphics_draw_text(ctx, pattern->name, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(name_x, -1, w - name_x - 60 - (margin - MARGIN), 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  char length[UI_TEXT_SIZE];
  if (id == s_pending) {
    snprintf(length, sizeof(length), "Saving…");
  } else {
    ui_round_text(pattern_ms(pattern), length, sizeof(length));
  }
  graphics_context_set_text_color(ctx, dim);
  graphics_draw_text(ctx, length, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(w - margin - 60, 3, 60, 18), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentRight, NULL);

  const int16_t bar_w = w - 2 * margin;
  graphics_context_set_fill_color(ctx, selected ? THEME_ON_ACCENT : THEME_LINE);
  graphics_fill_rect(ctx, GRect(margin, BAR_Y + BAR_HEIGHT / 2, bar_w, 1), 0, GCornerNone);
  const uint8_t count = ui_rhythm_spans(pattern->segments, pattern->count, bar_w, s_spans,
                                        UI_MAX_SPANS);
  graphics_context_set_fill_color(ctx, selected ? THEME_ON_ACCENT : THEME_ACCENT);
  for (uint8_t i = 0; i < count; i++) {
    graphics_fill_rect(ctx, GRect(margin + s_spans[i].x, BAR_Y, s_spans[i].w, BAR_HEIGHT), 0,
                       GCornerNone);
  }

  if (!selected) {
    graphics_context_set_fill_color(ctx, THEME_LINE);
    graphics_fill_rect(ctx, GRect(margin, bounds.size.h - 1, bar_w, 1), 0, GCornerNone);
  }
}

static void prv_select(MenuLayer *menu_layer, MenuIndex *index, void *context) {
  ringer_preview(index->row);
}

static void prv_select_long(MenuLayer *menu_layer, MenuIndex *index, void *context) {
  s_pending = index->row;
  snprintf(s_status_text, sizeof(s_status_text), "Saving %s…", pattern_get(s_pending)->name);
  prv_show_status();
  sync_pick_pattern(s_pending, prv_pick_done);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  AlarmSettings settings;
  store_load_settings(&settings);
  s_in_use = settings.pattern;
  s_pending = -1;

  s_menu_layer = menu_layer_create(layout_list_frame(bounds, 0));
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks){
    .get_num_rows = prv_num_rows,
    .get_header_height = prv_header_height,
    .get_cell_height = prv_cell_height,
    .draw_header = prv_draw_header,
    .draw_row = prv_draw_row,
    .select_click = prv_select,
    .select_long_click = prv_select_long,
  });
  menu_layer_set_normal_colors(s_menu_layer, THEME_BG, THEME_TEXT);
  menu_layer_set_highlight_colors(s_menu_layer, THEME_ACCENT, THEME_ON_ACCENT);
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  menu_layer_set_selected_index(s_menu_layer, (MenuIndex){.section = 0, .row = s_in_use},
                                MenuRowAlignNone, false);
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));

  s_status_layer = text_layer_create(
      GRect(0, bounds.size.h - FOOTER_HEIGHT, bounds.size.w, FOOTER_HEIGHT));
  text_layer_set_background_color(s_status_layer, THEME_SURFACE);
  text_layer_set_text_color(s_status_layer, THEME_TEXT);
  text_layer_set_text_alignment(s_status_layer, GTextAlignmentCenter);
  layer_set_hidden(text_layer_get_layer(s_status_layer), true);
  layer_add_child(root, text_layer_get_layer(s_status_layer));
#if defined(PBL_ROUND)
  // A long line wraps inside the curve of the screen.
  text_layer_enable_screen_text_flow_and_paging(s_status_layer, 4);
#endif

  s_status_bar = status_bar_layer_create();
  status_bar_layer_set_colors(s_status_bar, THEME_BG, THEME_TEXT);
  layer_add_child(root, status_bar_layer_get_layer(s_status_bar));
}

static void prv_window_unload(Window *window) {
  // Back, or the app closing: a preview must not outlive the screen.
  ringer_preview_stop();
  menu_layer_destroy(s_menu_layer);
  text_layer_destroy(s_status_layer);
  status_bar_layer_destroy(s_status_bar);
  window_destroy(s_window);
  s_window = NULL;
}

void vibration_window_push(void) {
  s_window = window_create();
  window_set_background_color(s_window, THEME_BG);
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
}
