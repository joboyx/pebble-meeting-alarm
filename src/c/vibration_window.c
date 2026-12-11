#include "vibration_window.h"

#include "pattern.h"
#include "ringer.h"
#include "store.h"
#include "sync.h"

#define HEADER_HEIGHT 42
#define FOOTER_HEIGHT 30
#define MARGIN 6

static Window *s_window;
static MenuLayer *s_menu_layer;
static TextLayer *s_status_layer;
// The pattern the alarm uses, as stored on the watch.
static int32_t s_in_use;
// The pattern sent to the phone and not ACKed yet; -1 when none.
static int32_t s_pending = -1;
static char s_status_text[48];

/*
 * Shows the status line under the list. It stays hidden until the first
 * pick, so the list has the whole screen until then. The smaller font is used
 * when the text is wider than the screen.
 */
static void prv_show_status(void) {
  const GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  layer_set_frame(menu_layer_get_layer(s_menu_layer),
                  GRect(0, 0, bounds.size.w, bounds.size.h - FOOTER_HEIGHT));
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  const GSize size = graphics_text_layout_get_content_size(
      s_status_text, font, GRect(0, 0, 1000, FOOTER_HEIGHT), GTextOverflowModeWordWrap,
      GTextAlignmentLeft);
  if (size.w > bounds.size.w - 4) {
    font = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  }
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

static void prv_draw_header(GContext *ctx, const Layer *cell, uint16_t section, void *context) {
  const int16_t width = layer_get_bounds(cell).size.w - 2 * MARGIN;
  graphics_context_set_text_color(ctx, GColorBlack);
  graphics_draw_text(ctx, "Vibrations", fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(MARGIN, -2, width, 22), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft, NULL);
  graphics_draw_text(ctx, "Select: feel · Hold Select: use",
                     fonts_get_system_font(FONT_KEY_GOTHIC_14), GRect(MARGIN, 20, width, 18),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
}

static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  const int32_t id = index->row;
  const char *mark = NULL;
  if (id == s_pending) {
    mark = "Saving…";
  } else if (id == s_in_use) {
    mark = "In use";
  }
  menu_cell_basic_draw(ctx, cell, pattern_get(id)->name, mark, NULL);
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

  s_menu_layer = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks){
    .get_num_rows = prv_num_rows,
    .get_header_height = prv_header_height,
    .draw_header = prv_draw_header,
    .draw_row = prv_draw_row,
    .select_click = prv_select,
    .select_long_click = prv_select_long,
  });
  menu_layer_set_highlight_colors(s_menu_layer, GColorOrange, GColorBlack);
  menu_layer_set_click_config_onto_window(s_menu_layer, window);
  menu_layer_set_selected_index(s_menu_layer, (MenuIndex){.section = 0, .row = s_in_use},
                                MenuRowAlignNone, false);
  layer_add_child(root, menu_layer_get_layer(s_menu_layer));

  s_status_layer = text_layer_create(
      GRect(0, bounds.size.h - FOOTER_HEIGHT, bounds.size.w, FOOTER_HEIGHT));
  text_layer_set_background_color(s_status_layer, GColorBlack);
  text_layer_set_text_color(s_status_layer, GColorWhite);
  text_layer_set_text_alignment(s_status_layer, GTextAlignmentCenter);
  layer_set_hidden(text_layer_get_layer(s_status_layer), true);
  layer_add_child(root, text_layer_get_layer(s_status_layer));
}

static void prv_window_unload(Window *window) {
  // Back, or the app closing: a preview must not outlive the screen.
  ringer_preview_stop();
  menu_layer_destroy(s_menu_layer);
  text_layer_destroy(s_status_layer);
  window_destroy(s_window);
  s_window = NULL;
}

void vibration_window_push(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
}
