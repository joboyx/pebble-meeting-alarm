#include "alarm_window.h"

#include "draw.h"
#include "format.h"
#include "layout.h"
#include "pattern.h"
#include "ringer.h"
#include "store.h"
#include "theme.h"
#include "ui_logic.h"

#define MARGIN 6
// The bell and its pulsing rings, below the clock.
#define BELL_Y 58
#define DISC_R 25
#define BADGE_Y 62
#define BADGE_R 28
// Pulse: frames of the ring animation, and frames in one breath.
#define PULSE_FRAME_MS 100
#define PULSE_FRAMES 10
// The snooze confirmation shows this long before the app moves on.
#define SNOOZED_HOLD_MS 1500
#define TEXT_SIZE 64
// Side inset of the title on the snoozed and missed screens, low on the screen.
#define LOW_TEXT_INSET PBL_IF_ROUND_ELSE(28, MARGIN)
// The title of a ringing alarm: a round screen has room for two lines beside the action bar.
#define TITLE_INSET PBL_IF_ROUND_ELSE(32, MARGIN)
#define TITLE_BOTTOM(height) PBL_IF_ROUND_ELSE((height) - 44, (height))

static Window *s_window;
static Layer *s_canvas;
static StatusBarLayer *s_status_bar;
static ActionBarLayer *s_action_bar;
static GBitmap *s_icon_snooze;
static GBitmap *s_icon_dismiss;
static Alarm s_alarm;
static bool s_test;
static AlarmSettings s_settings;
static UiAlarmState s_state;
// The time Up snoozes to; 0 when Up dismisses like the other buttons.
static time_t s_snooze_time;
static bool s_snooze_refused;
static AlarmDismissedHandler s_on_dismissed;
static AlarmSnoozeHandler s_on_snooze;
static AppTimer *s_pulse_timer;
static uint8_t s_pulse_frame;
static AppTimer *s_hold_timer;

static void prv_duration_text(int32_t seconds, char *buffer, size_t size) {
  if (seconds < 60) {
    snprintf(buffer, size, "%ld s", (long)seconds);
  } else {
    snprintf(buffer, size, "%ld min", (long)(seconds / 60));
  }
}

static UiLook prv_look(void) {
  return ui_alarm_look(s_state, s_alarm.meeting_start, time(NULL));
}

static bool prv_ringing(UiLook look) {
  return look == UI_LOOK_SOON || look == UI_LOOK_NOW;
}

// Up snoozes only while this holds; else it dismisses like the other buttons.
static bool prv_snooze_offered(void) {
  return s_state == UI_ALARM_RINGING && !s_snooze_refused &&
         plan_snooze_offered(s_snooze_time, time(NULL));
}

// The screen fill: house dark, except the navy snooze confirmation.
static GColor prv_fill(UiLook look) {
  return look == UI_LOOK_SNOOZED ? THEME_SURFACE : THEME_BG;
}

// The accent of a ringing look: blue before the start, pink-red at the start.
static GColor prv_accent(UiLook look) {
  return look == UI_LOOK_NOW ? THEME_ALARM_NOW : THEME_ACCENT;
}

// Recolours the opaque entries of a palette icon, so the icon colour comes from the theme.
static void prv_tint(GBitmap *bitmap, GColor color) {
  const GBitmapFormat format = gbitmap_get_format(bitmap);
  int count = 0;
  switch (format) {
    case GBitmapFormat1BitPalette: count = 2; break;
    case GBitmapFormat2BitPalette: count = 4; break;
    case GBitmapFormat4BitPalette: count = 16; break;
    default: return;
  }
  GColor *palette = gbitmap_get_palette(bitmap);
  for (int i = 0; i < count; i++) {
    if (palette[i].a) {
      palette[i] = color;
    }
  }
}

/*
 * Matches the status bar and the action bar to the look: the action bar shows
 * only while the alarm rings, and the zz only while Up snoozes.
 */
static void prv_apply_look(void) {
  if (!s_window) {
    return;
  }
  const UiLook look = prv_look();
  const bool ringing = prv_ringing(look);
  const GRect bounds = layer_get_bounds(window_get_root_layer(s_window));
  // A round action bar leaves the top free, and beside the middle the curve would cut the clock.
  const int16_t width = bounds.size.w - (ringing ? PBL_IF_ROUND_ELSE(0, ACTION_BAR_WIDTH) : 0);
  layer_set_frame(status_bar_layer_get_layer(s_status_bar),
                  GRect(0, 0, width, STATUS_BAR_LAYER_HEIGHT));
  status_bar_layer_set_colors(s_status_bar, prv_fill(look), THEME_TEXT);
  layer_set_hidden(action_bar_layer_get_layer(s_action_bar), !ringing);
  if (ringing && prv_snooze_offered()) {
    action_bar_layer_set_icon(s_action_bar, BUTTON_ID_UP, s_icon_snooze);
  } else {
    action_bar_layer_clear_icon(s_action_bar, BUTTON_ID_UP);
  }
  layer_mark_dirty(s_canvas);
}

static void prv_pulse(void *context) {
  s_pulse_timer = NULL;
  if (s_state != UI_ALARM_RINGING || !s_window) {
    return;
  }
  s_pulse_frame = (s_pulse_frame + 1) % PULSE_FRAMES;
  // Also moves the look from before the start to the start while it rings.
  prv_apply_look();
  s_pulse_timer = app_timer_register(PULSE_FRAME_MS, prv_pulse, NULL);
}

static void prv_start_pulse(void) {
  if (!s_pulse_timer) {
    s_pulse_timer = app_timer_register(PULSE_FRAME_MS, prv_pulse, NULL);
  }
}

// Draws text in a box and returns the height it used.
static int16_t prv_text(GContext *ctx, const char *text, const char *font_key, GRect box,
                        GColor color) {
  const GFont font = fonts_get_system_font(font_key);
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentCenter, NULL);
  return graphics_text_layout_get_content_size(text, font, box,
                                               GTextOverflowModeTrailingEllipsis,
                                               GTextAlignmentCenter).h;
}

// Ringing: pulsing rings round the bell, the start time, the time to start and the title.
static void prv_draw_ringing(GContext *ctx, UiLook look, int16_t w, int16_t h) {
  const GColor accent = prv_accent(look);
  const int16_t cx = w / 2;
  // A triangle wave 0..5..0 over one breath.
  const int16_t breath = s_pulse_frame <= PULSE_FRAMES / 2 ? s_pulse_frame
                                                          : PULSE_FRAMES - s_pulse_frame;
  // Two accent rings breathe round a white bell on a SURFACE disc.
  graphics_context_set_antialiased(ctx, true);
  graphics_context_set_stroke_color(ctx, accent);
  graphics_context_set_stroke_width(ctx, 2);
  graphics_draw_circle(ctx, GPoint(cx, BELL_Y), 34 + breath * 3 / 5);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_circle(ctx, GPoint(cx, BELL_Y), 29 + breath * 2 / 5);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_context_set_fill_color(ctx, THEME_SURFACE);
  graphics_fill_circle(ctx, GPoint(cx, BELL_Y), DISC_R);
  draw_bell(ctx, GPoint(cx, BELL_Y + 1), 28, THEME_TEXT);

  draw_clock_hero(ctx, s_alarm.meeting_start, cx, 90,
                  fonts_get_system_font(FONT_KEY_LECO_38_BOLD_NUMBERS), THEME_TEXT);

  char when[UI_TEXT_SIZE];
  const char *when_font = FONT_KEY_GOTHIC_18_BOLD;
  GColor when_color = accent;
  if (s_snooze_refused) {
    snprintf(when, sizeof(when), "Can't snooze: another alarm is due");
    when_font = FONT_KEY_GOTHIC_14_BOLD;
    when_color = THEME_WARN;
  } else {
    ui_starts_text(s_alarm.meeting_start - time(NULL), when, sizeof(when));
  }
  int16_t y = 132;
  y += prv_text(ctx, when, when_font, GRect(MARGIN, y, w - 2 * MARGIN, 36), when_color);

  const int16_t title_h = prv_text(ctx, s_alarm.title, FONT_KEY_GOTHIC_28_BOLD,
                                   GRect(TITLE_INSET, y, w - 2 * TITLE_INSET,
                                         s_test ? 32 : TITLE_BOTTOM(h) - y),
                                   THEME_TEXT);
  if (s_test) {
    char limit[16];
    prv_duration_text(s_settings.ring_s, limit, sizeof(limit));
    char line[TEXT_SIZE];
    snprintf(line, sizeof(line), "%s · up to %s", pattern_get(s_settings.pattern)->name, limit);
    prv_text(ctx, line, FONT_KEY_GOTHIC_18, GRect(MARGIN, y + title_h, w - 2 * MARGIN, 22),
             THEME_TEXT_DIM);
  }
}

// Snoozed: a zz badge, "Snoozed", when it rings again, and the title.
static void prv_draw_snoozed(GContext *ctx, int16_t w) {
  const int16_t cx = w / 2;
  graphics_context_set_fill_color(ctx, THEME_SNOOZE);
  graphics_fill_circle(ctx, GPoint(cx, BADGE_Y), BADGE_R);
  graphics_context_set_text_color(ctx, THEME_SURFACE);
  graphics_draw_text(ctx, "z", fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
                     GRect(cx - 19, BADGE_Y - 16, 18, 32), GTextOverflowModeFill,
                     GTextAlignmentCenter, NULL);
  graphics_draw_text(ctx, "Z", fonts_get_system_font(FONT_KEY_BITHAM_30_BLACK),
                     GRect(cx - 5, BADGE_Y - 28, 24, 36), GTextOverflowModeFill,
                     GTextAlignmentCenter, NULL);
  prv_text(ctx, "Snoozed", FONT_KEY_GOTHIC_24_BOLD, GRect(0, 96, w, 30), THEME_TEXT);
  prv_text(ctx, "rings again at", FONT_KEY_GOTHIC_18, GRect(0, 122, w, 22), THEME_SNOOZE);
  draw_clock_hero(ctx, s_snooze_time, cx, 138, fonts_get_system_font(FONT_KEY_LECO_38_BOLD_NUMBERS),
                  THEME_TEXT);
  prv_text(ctx, s_alarm.title, FONT_KEY_GOTHIC_18_BOLD,
           GRect(LOW_TEXT_INSET, 186, w - 2 * LOW_TEXT_INSET, 22), THEME_TEXT);
}

// Missed: a slashed bell, "Missed", the title, when it started, and the close hint.
static void prv_draw_missed(GContext *ctx, int16_t w, int16_t h) {
  const int16_t cx = w / 2;
  graphics_context_set_fill_color(ctx, THEME_SURFACE);
  graphics_fill_circle(ctx, GPoint(cx, BADGE_Y), BADGE_R);
  draw_bell(ctx, GPoint(cx, BADGE_Y + 1), 30, THEME_TEXT_DIM);
  draw_slash(ctx, GPoint(cx, BADGE_Y), 32, THEME_TEXT, THEME_SURFACE);
  prv_text(ctx, "Missed", FONT_KEY_GOTHIC_24_BOLD, GRect(0, 96, w, 30), THEME_WARN);
  int16_t y = 122;
  y += prv_text(ctx, s_alarm.title, FONT_KEY_GOTHIC_28_BOLD,
                GRect(LOW_TEXT_INSET, y, w - 2 * LOW_TEXT_INSET, 60), THEME_TEXT);
  char clock[FORMAT_WHEN_SIZE];
  format_clock(s_alarm.meeting_start, clock, sizeof(clock));
  char started[UI_TEXT_SIZE];
  snprintf(started, sizeof(started), "started %s", clock);
  prv_text(ctx, started, FONT_KEY_GOTHIC_18, GRect(0, y, w, 22), THEME_TEXT_DIM);
  graphics_context_set_fill_color(ctx, THEME_LINE);
  graphics_fill_rect(ctx, GRect(0, h - LAYOUT_HINT_FROM_BOTTOM - 2, w, 1), 0, GCornerNone);
  prv_text(ctx, "Any button: close", FONT_KEY_GOTHIC_14_BOLD,
           GRect(0, h - LAYOUT_HINT_FROM_BOTTOM, w, 18), THEME_TEXT_DIM);
}

static void prv_draw_done(GContext *ctx, int16_t w) {
  prv_text(ctx, "Dismissed", FONT_KEY_GOTHIC_24_BOLD, GRect(0, 80, w, 30), THEME_TEXT);
  prv_text(ctx, s_alarm.title, FONT_KEY_GOTHIC_18_BOLD, GRect(MARGIN, 112, w - 2 * MARGIN, 44),
           THEME_TEXT_DIM);
}

static void prv_canvas_update(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const UiLook look = prv_look();
  graphics_context_set_fill_color(ctx, prv_fill(look));
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  switch (look) {
    case UI_LOOK_SOON:
    case UI_LOOK_NOW:
      prv_draw_ringing(ctx, look, bounds.size.w - ACTION_BAR_WIDTH, bounds.size.h);
      break;
    case UI_LOOK_SNOOZED: prv_draw_snoozed(ctx, bounds.size.w); break;
    case UI_LOOK_MISSED: prv_draw_missed(ctx, bounds.size.w, bounds.size.h); break;
    case UI_LOOK_DONE: prv_draw_done(ctx, bounds.size.w); break;
  }
}

static void prv_ring_timed_out(void) {
  s_state = UI_ALARM_MISSED;
  prv_apply_look();
}

static void prv_hold_done(void *context) {
  s_hold_timer = NULL;
  s_on_dismissed();
}

/*
 * Stops the ring. A dismiss hands over at once; a snooze first shows its
 * confirmation for SNOOZED_HOLD_MS (a button cuts it short).
 */
static void prv_stop(UiAlarmState state) {
  ringer_stop();
  s_state = state;
  prv_apply_look();
  if (state == UI_ALARM_SNOOZED) {
    s_hold_timer = app_timer_register(SNOOZED_HOLD_MS, prv_hold_done, NULL);
  } else {
    s_on_dismissed();
  }
}

static void prv_on_input(void) {
  if (s_hold_timer) {
    app_timer_cancel(s_hold_timer);
    prv_hold_done(NULL);
    return;
  }
  if (s_state == UI_ALARM_DISMISSED || s_state == UI_ALARM_SNOOZED) {
    alarm_window_close();
    return;
  }
  prv_stop(UI_ALARM_DISMISSED);
}

static void prv_click(ClickRecognizerRef recognizer, void *context) {
  prv_on_input();
}

static void prv_up_click(ClickRecognizerRef recognizer, void *context) {
  if (!prv_snooze_offered()) {
    prv_on_input();
    return;
  }
  switch (s_on_snooze()) {
    case PLAN_SNOOZE_OK: prv_stop(UI_ALARM_SNOOZED); break;
    case PLAN_SNOOZE_REFUSED:
      s_snooze_refused = true;
      prv_apply_look();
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

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_canvas, prv_canvas_update);
  layer_add_child(root, s_canvas);

  s_status_bar = status_bar_layer_create();
  layer_add_child(root, status_bar_layer_get_layer(s_status_bar));

  s_icon_snooze = gbitmap_create_with_resource(RESOURCE_ID_ACTION_SNOOZE);
  s_icon_dismiss = gbitmap_create_with_resource(RESOURCE_ID_ACTION_DISMISS);
  prv_tint(s_icon_snooze, THEME_TEXT);
  prv_tint(s_icon_dismiss, THEME_TEXT);
  s_action_bar = action_bar_layer_create();
  action_bar_layer_set_background_color(s_action_bar, THEME_SURFACE);
  action_bar_layer_set_icon(s_action_bar, BUTTON_ID_SELECT, s_icon_dismiss);
  action_bar_layer_set_icon(s_action_bar, BUTTON_ID_DOWN, s_icon_dismiss);
  // The buttons work the same with the bar hidden (snoozed, missed).
  action_bar_layer_set_click_config_provider(s_action_bar, prv_click_config);
  action_bar_layer_add_to_window(s_action_bar, window);
  prv_apply_look();
}

static void prv_window_unload(Window *window) {
  ringer_stop();
  if (s_pulse_timer) {
    app_timer_cancel(s_pulse_timer);
    s_pulse_timer = NULL;
  }
  if (s_hold_timer) {
    app_timer_cancel(s_hold_timer);
    s_hold_timer = NULL;
  }
  action_bar_layer_destroy(s_action_bar);
  gbitmap_destroy(s_icon_snooze);
  gbitmap_destroy(s_icon_dismiss);
  status_bar_layer_destroy(s_status_bar);
  layer_destroy(s_canvas);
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
  s_state = UI_ALARM_RINGING;
  s_snooze_time = s_settings.snooze ? plan_snooze_time(alarm, time(NULL)) : 0;
  s_snooze_refused = false;
  if (s_hold_timer) {
    // A new alarm replaces a snooze confirmation that still shows.
    app_timer_cancel(s_hold_timer);
    s_hold_timer = NULL;
  }
  if (s_window) {
    prv_apply_look();
  } else {
    s_window = window_create();
    window_set_background_color(s_window, THEME_BG);
    window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_window_load,
      .unload = prv_window_unload,
    });
    window_stack_push(s_window, true);
  }
  ringer_start(&s_settings, prv_ring_timed_out);
  prv_start_pulse();
}

bool alarm_window_is_open(void) {
  return s_window != NULL;
}

void alarm_window_close(void) {
  if (s_window) {
    window_stack_remove(s_window, true);
  }
}
