#pragma once

#include <pebble.h>

/*
 * Layout values that differ between the rectangular Pebble Time 2 (emery) and
 * the round Pebble Round 2 (gabbro). A round screen is narrow at the top and
 * the bottom, so its lines there sit nearer the middle, and its lists keep the
 * selected row in the centre, where the screen is widest.
 */

/**
 * Side inset of a list row. On a round screen this is the inset of the
 * selected row, which is always in the centre.
 */
#define LAYOUT_ROW_INSET PBL_IF_ROUND_ELSE(12, 0)

/**
 * Side inset of a list row above or below the centre of a round screen.
 */
#define LAYOUT_SIDE_ROW_INSET 44

/**
 * Top of the hint line at the bottom of a full-screen message, from the
 * bottom of the screen.
 */
#define LAYOUT_HINT_FROM_BOTTOM PBL_IF_ROUND_ELSE(46, 20)

/**
 * Height of the bar with one line of text under a list.
 *
 * @param rect_height The height on a rectangular screen.
 */
#define LAYOUT_FOOTER_HEIGHT(rect_height) PBL_IF_ROUND_ELSE(38, (rect_height))

/**
 * Returns the frame of a list between the status bar and a footer. On a round
 * screen the space above the list equals the space below it, so the selected
 * row is in the middle of the screen.
 *
 * @param bounds The bounds of the window's root layer.
 * @param footer_height The height of the footer; 0 without one.
 * @return The frame for the list's menu layer.
 */
static inline GRect layout_list_frame(GRect bounds, int16_t footer_height) {
#if defined(PBL_ROUND)
  const int16_t edge = footer_height > STATUS_BAR_LAYER_HEIGHT ? footer_height
                                                               : STATUS_BAR_LAYER_HEIGHT;
  return GRect(0, edge, bounds.size.w, bounds.size.h - 2 * edge);
#else
  return GRect(0, STATUS_BAR_LAYER_HEIGHT, bounds.size.w,
               bounds.size.h - STATUS_BAR_LAYER_HEIGHT - footer_height);
#endif
}
