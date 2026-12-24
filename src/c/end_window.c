#include "end_window.h"

#include "draw.h"
#include "ringer.h"
#include "theme.h"
#include "ui_logic.h"

// The screen shows this long before the app moves on.
#define SHOW_MS 10000
#define MARGIN 6
// The clock icon, where the alarm screen has its bell.
#define ICON_Y 58
#define DISC_R 25
#define FACE_R 14
#define TITLE_INSET PBL_IF_ROUND_ELSE(34, MARGIN)
#define TITLE_BOTTOM(height) PBL_IF_ROUND_ELSE((height) - 44, (height))

static Window *s_window;
static Layer *s_canvas;
static StatusBarLayer *s_status_bar;
static Alarm s_reminder;
static EndReminderDoneHandler s_on_done;
static AppTimer *s_show_timer;
static bool s_closing;

static void prv_text(GContext *ctx, const char *text, const char *font_key, GRect box,
                     GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font_key), box,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}

static void prv_draw_clock(GContext *ctx, GPoint center) {
  graphics_context_set_antialiased(ctx, true);
  graphics_context_set_fill_color(ctx, THEME_SURFACE);
  graphics_fill_circle(ctx, center, DISC_R);
  graphics_context_set_stroke_color(ctx, THEME_TEXT);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_circle(ctx, center, FACE_R);
  graphics_draw_line(ctx, center, GPoint(center.x, center.y - 8));
  graphics_draw_line(ctx, center, GPoint(center.x + 6, center.y));
}

static void prv_canvas_update(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const int16_t w = bounds.size.w;
  graphics_context_set_fill_color(ctx, THEME_BG);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  prv_draw_clock(ctx, GPoint(w / 2, ICON_Y));
  // In an end reminder, meeting_start is the meeting end.
  draw_clock_hero(ctx, s_reminder.meeting_start, w / 2, 90,
                  fonts_get_system_font(FONT_KEY_LECO_38_BOLD_NUMBERS), THEME_TEXT);
  char when[UI_TEXT_SIZE];
  if (s_closing) {
    snprintf(when, sizeof(when), "Closing…");
  } else {
    ui_ends_text(s_reminder.meeting_start - time(NULL), when, sizeof(when));
  }
  prv_text(ctx, when, FONT_KEY_GOTHIC_18_BOLD, GRect(MARGIN, 132, w - 2 * MARGIN, 22),
           THEME_ACCENT);
  prv_text(ctx, s_reminder.title, FONT_KEY_GOTHIC_28_BOLD,
           GRect(TITLE_INSET, 150, w - 2 * TITLE_INSET, TITLE_BOTTOM(bounds.size.h) - 150),
           THEME_TEXT);
}

static void prv_stop_timer(void) {
  if (s_show_timer) {
    app_timer_cancel(s_show_timer);
    s_show_timer = NULL;
  }
}

static void prv_shown(void *context) {
  s_show_timer = NULL;
  s_closing = true;
  layer_mark_dirty(s_canvas);
  s_on_done();
}

// The first press ends the reminder; a second one does not wait for the sync.
static void prv_click(ClickRecognizerRef recognizer, void *context) {
  if (s_closing) {
    end_window_close();
    return;
  }
  prv_stop_timer();
  prv_shown(NULL);
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_BACK, prv_click);
  window_single_click_subscribe(BUTTON_ID_UP, prv_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_click);
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_canvas, prv_canvas_update);
  layer_add_child(root, s_canvas);
  s_status_bar = status_bar_layer_create();
  status_bar_layer_set_colors(s_status_bar, THEME_BG, THEME_TEXT);
  layer_add_child(root, status_bar_layer_get_layer(s_status_bar));
}

static void prv_window_unload(Window *window) {
  prv_stop_timer();
  status_bar_layer_destroy(s_status_bar);
  layer_destroy(s_canvas);
  window_destroy(s_window);
  s_window = NULL;
}

void end_window_show(const Alarm *reminder, EndReminderDoneHandler on_done) {
  s_reminder = *reminder;
  s_on_done = on_done;
  s_closing = false;
  prv_stop_timer();
  if (s_window) {
    layer_mark_dirty(s_canvas);
  } else {
    s_window = window_create();
    window_set_background_color(s_window, THEME_BG);
    window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_window_load,
      .unload = prv_window_unload,
    });
    window_set_click_config_provider(s_window, prv_click_config);
    window_stack_push(s_window, true);
  }
  ringer_end_buzz();
  s_show_timer = app_timer_register(SHOW_MS, prv_shown, NULL);
  APP_LOG(APP_LOG_LEVEL_INFO, "End reminder: meeting ends at %ld", (long)s_reminder.meeting_start);
}

void end_window_close(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
}
