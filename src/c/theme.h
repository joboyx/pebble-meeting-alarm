#pragma once

#include <pebble.h>

/*
 * The app's colours. Every screen takes its colours from these names only,
 * so a palette change is an edit of this file.
 */

/**
 * Screen background.
 */
#define THEME_BG GColorBlack

/**
 * Raised surfaces: the footer, the action bar, the snoozed screen. On BG it
 * reads as a soft tint, not an edge.
 */
#define THEME_SURFACE GColorOxfordBlue

/**
 * Main text.
 */
#define THEME_TEXT GColorWhite

/**
 * Secondary text: alarm lines, hints, help text.
 */
#define THEME_TEXT_DIM GColorLightGray

/**
 * Separator lines, the base line of a rhythm bar, the countdown pill, the
 * off-screen icon disc, the missed screen.
 */
#define THEME_LINE GColorDarkGray

/**
 * Selection fill, section headers, icons on the list, the rhythm bars.
 */
#define THEME_ACCENT GColorPictonBlue

/**
 * Text and icons drawn on an ACCENT or ALARM_SOON fill (8.6:1 and 6.7:1;
 * white would be 2.4:1 and 3.1:1).
 */
#define THEME_ON_ACCENT GColorBlack

/**
 * Informational marks: the moving sync bar.
 */
#define THEME_INFO GColorElectricBlue

/**
 * Snooze marks: the disc and the "rings again at" line of the snoozed screen.
 */
#define THEME_SNOOZE GColorBabyBlueEyes

/**
 * Alarm screen fill while it rings before the meeting start.
 */
#define THEME_ALARM_SOON GColorSunsetOrange

/**
 * Alarm screen fill while it rings at or after the meeting start.
 */
#define THEME_ALARM_NOW GColorFolly

/**
 * Text and icons on the ALARM_NOW fill: 3.9:1, enough for the large alarm
 * text; the two alarm fills differ mostly by this ink.
 */
#define THEME_ON_ALARM_NOW GColorWhite

/**
 * Good state: the sync check mark.
 */
#define THEME_OK GColorInchworm

/**
 * Warning state: the sync error mark, the "Missed" line.
 */
#define THEME_WARN GColorRajah
