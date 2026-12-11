#pragma once

#include <pebble.h>

/*
 * Small icons drawn with graphics calls, shared by the screens. Each takes a
 * centre and a size in pixels, so one shape serves a list row and a hero.
 */

/**
 * Draws a filled bell.
 *
 * @param ctx The graphics context.
 * @param center Centre of the bell.
 * @param size Height of the bell in pixels.
 * @param color Fill colour.
 */
void draw_bell(GContext *ctx, GPoint center, int16_t size, GColor color);

/**
 * Draws a slash from top left to bottom right across an icon, with an
 * outline in the colour behind it so it reads on top of the icon.
 *
 * @param ctx The graphics context.
 * @param center Centre of the slash.
 * @param size Length of each side of the box the slash crosses.
 * @param color Slash colour.
 * @param outline Outline colour, usually the colour behind the icon.
 */
void draw_slash(GContext *ctx, GPoint center, int16_t size, GColor color, GColor outline);

/**
 * Draws a check mark.
 *
 * @param ctx The graphics context.
 * @param center Centre of the mark.
 * @param size Width of the mark in pixels.
 * @param color Stroke colour.
 * @param stroke Stroke width in pixels.
 */
void draw_check(GContext *ctx, GPoint center, int16_t size, GColor color, uint8_t stroke);

/**
 * Draws a calendar page: a filled frame with two rings and an open sheet.
 *
 * @param ctx The graphics context.
 * @param center Centre of the page.
 * @param size Width of the page in pixels.
 * @param color Frame colour.
 * @param sheet Sheet colour, usually the colour behind the icon.
 */
void draw_calendar(GContext *ctx, GPoint center, int16_t size, GColor color, GColor sheet);

/**
 * Draws a clock time as a hero: the numerals in a large numeral font and the
 * AM/PM suffix (12 h style) in a small font beside them, both on one
 * baseline, the pair centred on center_x.
 *
 * @param ctx The graphics context.
 * @param time The time (unix seconds), shown in the watch's 12 h or 24 h style.
 * @param center_x Horizontal centre of the pair.
 * @param top Top of the numerals' text box.
 * @param numerals Font of the numerals (a LECO numbers font).
 * @param color Text colour.
 */
void draw_clock_hero(GContext *ctx, time_t time, int16_t center_x, int16_t top, GFont numerals,
                     GColor color);

/**
 * Splits the clock text of a time into its numerals ("11:00") and its AM/PM
 * suffix ("AM"; empty in 24 h style).
 *
 * @param time The time (unix seconds).
 * @param numerals Receives the numerals; FORMAT_WHEN_SIZE bytes.
 * @param suffix Receives the suffix; at least 3 bytes.
 */
void draw_clock_parts(time_t time, char *numerals, char *suffix);
