#include "draw.h"

#include "format.h"

// Gap between the numerals and the AM/PM suffix.
#define SUFFIX_GAP 3
// Rows from the top of a numeral box to the digits' baseline, per font height.
#define LECO_BASELINE_NUM 5
#define LECO_BASELINE_DEN 6
// Rows from the top of a Gothic 14 bold box to its baseline.
#define GOTHIC_14_BASELINE 12

static int16_t prv_scale(int16_t size, int16_t num, int16_t den) {
  return (int16_t)((size * num + den / 2) / den);
}

void draw_bell(GContext *ctx, GPoint c, int16_t s, GColor color) {
  graphics_context_set_fill_color(ctx, color);
  const int16_t half = prv_scale(s, 30, 100);
  const int16_t top = c.y - prv_scale(s, 42, 100);
  // Dome and body.
  graphics_fill_rect(ctx, GRect(c.x - half, top, 2 * half + 1, prv_scale(s, 62, 100)), half,
                     GCornersTop);
  // Flared rim.
  const int16_t rim = prv_scale(s, 41, 100);
  graphics_fill_rect(ctx, GRect(c.x - rim, c.y + prv_scale(s, 14, 100), 2 * rim + 1,
                                prv_scale(s, 14, 100) + 1),
                     1, GCornersAll);
  // Clapper and the knob on top.
  graphics_fill_circle(ctx, GPoint(c.x, c.y + prv_scale(s, 33, 100)), prv_scale(s, 11, 100));
  const int16_t knob = prv_scale(s, 6, 100);
  graphics_fill_rect(ctx, GRect(c.x - knob, top - 2 * knob, 2 * knob + 1, 2 * knob + 1), 0,
                     GCornerNone);
}

void draw_slash(GContext *ctx, GPoint c, int16_t s, GColor color, GColor outline) {
  const int16_t h = s / 2;
  const GPoint from = GPoint(c.x - h, c.y - h);
  const GPoint to = GPoint(c.x + h, c.y + h);
  graphics_context_set_antialiased(ctx, true);
  graphics_context_set_stroke_color(ctx, outline);
  graphics_context_set_stroke_width(ctx, (uint8_t)(prv_scale(s, 20, 100) | 1));
  graphics_draw_line(ctx, from, to);
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, (uint8_t)(prv_scale(s, 9, 100) | 1));
  graphics_draw_line(ctx, from, to);
  graphics_context_set_stroke_width(ctx, 1);
}

void draw_check(GContext *ctx, GPoint c, int16_t s, GColor color, uint8_t stroke) {
  const GPoint left = GPoint(c.x - s / 2, c.y);
  const GPoint low = GPoint(c.x - s / 8, c.y + prv_scale(s, 38, 100));
  const GPoint right = GPoint(c.x + s / 2, c.y - prv_scale(s, 40, 100));
  graphics_context_set_antialiased(ctx, true);
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, stroke);
  graphics_draw_line(ctx, left, low);
  graphics_draw_line(ctx, low, right);
  graphics_context_set_stroke_width(ctx, 1);
}

void draw_calendar(GContext *ctx, GPoint c, int16_t s, GColor color, GColor sheet) {
  const int16_t half = s / 2;
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, GRect(c.x - half, c.y - prv_scale(s, 40, 100), s, prv_scale(s, 85, 100)),
                     prv_scale(s, 10, 100), GCornersAll);
  const int16_t ring_w = prv_scale(s, 10, 100);
  const int16_t ring_h = prv_scale(s, 20, 100);
  const int16_t ring_y = c.y - prv_scale(s, 52, 100);
  graphics_fill_rect(ctx, GRect(c.x - prv_scale(s, 28, 100), ring_y, ring_w, ring_h), 0,
                     GCornerNone);
  graphics_fill_rect(ctx, GRect(c.x + prv_scale(s, 18, 100), ring_y, ring_w, ring_h), 0,
                     GCornerNone);
  graphics_context_set_fill_color(ctx, sheet);
  const int16_t inset = prv_scale(s, 9, 100);
  graphics_fill_rect(ctx, GRect(c.x - half + inset, c.y - prv_scale(s, 15, 100), s - 2 * inset,
                                prv_scale(s, 52, 100)),
                     0, GCornerNone);
}

void draw_clock_parts(time_t time, char *numerals, char *suffix) {
  format_clock(time, numerals, FORMAT_WHEN_SIZE);
  suffix[0] = '\0';
  char *space = strchr(numerals, ' ');
  if (space) {
    strncpy(suffix, space + 1, 2);
    suffix[2] = '\0';
    *space = '\0';
  }
}

void draw_clock_hero(GContext *ctx, time_t time, int16_t center_x, int16_t top, GFont numerals,
                     GColor color) {
  char digits[FORMAT_WHEN_SIZE];
  char suffix[3];
  draw_clock_parts(time, digits, suffix);
  const GFont small = fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD);
  const GRect wide = GRect(0, 0, 400, 80);
  const GSize num = graphics_text_layout_get_content_size(digits, numerals, wide,
                                                          GTextOverflowModeFill,
                                                          GTextAlignmentLeft);
  int16_t total = num.w;
  GSize suf = GSizeZero;
  if (suffix[0]) {
    suf = graphics_text_layout_get_content_size(suffix, small, wide, GTextOverflowModeFill,
                                                GTextAlignmentLeft);
    total += SUFFIX_GAP + suf.w;
  }
  const int16_t left = center_x - total / 2;
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, digits, numerals, GRect(left, top, num.w + 4, num.h + 8),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  if (suffix[0]) {
    const int16_t baseline = top + prv_scale(num.h, LECO_BASELINE_NUM, LECO_BASELINE_DEN);
    graphics_draw_text(ctx, suffix, small,
                       GRect(left + num.w + SUFFIX_GAP, baseline - GOTHIC_14_BASELINE,
                             suf.w + 4, 20),
                       GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  }
}
