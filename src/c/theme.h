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
 * Raised surfaces: the footer, the action bar, the snoozed screen, the disc
 * behind the bell of the alarm and missed screens. On BG it reads as a soft
 * tint, not an edge.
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
 * off-screen icon disc, the rule above the missed screen's hint.
 */
#define THEME_LINE GColorDarkGray

/**
 * Selection fill, section headers, icons on the list, the rhythm bars; on the
 * alarm screen before the meeting start, the rings round the bell and the
 * "starts in" line (8.5:1 on BG).
 */
#define THEME_ACCENT GColorPictonBlue

/**
 * Text and icons drawn on an ACCENT fill (8.6:1; white would be 2.4:1).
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
 * Accent of the alarm screen while it rings at or after the meeting start
 * (a 0 min lead, a snooze ring): the rings round the bell and the "starting
 * now" line (5.4:1 on BG). An accent only, never a fill.
 */
#define THEME_ALARM_NOW GColorFolly

/**
 * Good state: the sync check mark.
 */
#define THEME_OK GColorInchworm

/**
 * Warning state: the sync error mark, the "Missed" line, the "Can't snooze"
 * line of the alarm screen.
 */
#define THEME_WARN GColorRajah
