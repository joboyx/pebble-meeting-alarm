#pragma once

/*
 * Pure text and geometry rules of the watch screens. Standard C headers
 * only, no <pebble.h>: tests/c/ compiles ui_logic.c with the host compiler.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * Buffer size that fits every short text below (countdowns, labels, lines).
 */
#define UI_TEXT_SIZE 48

/**
 * Buffer size of a glance subtitle: the launcher takes at most 150 bytes.
 */
#define UI_GLANCE_SIZE 151

/**
 * Most day sections on the main list: one per alarm at most.
 */
#define UI_MAX_SECTIONS 8

/**
 * Most rhythm-bar blocks: one per "on" step of the longest pattern.
 */
#define UI_MAX_SPANS 128

/**
 * State of the alarm screen.
 */
typedef enum {
  UI_ALARM_RINGING,
  UI_ALARM_MISSED,     // the ring limit passed with no button
  UI_ALARM_DISMISSED,  // dismissed; the app waits for its sync before it exits
  UI_ALARM_SNOOZED,    // snoozed; the confirmation shows before the exit
} UiAlarmState;

/**
 * Look of the alarm screen: its fill and layout.
 */
typedef enum {
  UI_LOOK_SOON,     // ringing before the meeting start
  UI_LOOK_NOW,      // ringing at or after the meeting start
  UI_LOOK_SNOOZED,  // the snooze confirmation
  UI_LOOK_MISSED,   // the missed screen
  UI_LOOK_DONE,     // dismissed, waiting for the exit
} UiLook;

/**
 * One block of a rhythm bar: x offset and width in pixels.
 */
typedef struct {
  int16_t x;
  int16_t w;
} UiSpan;

/**
 * Counts the days from today to a local date.
 *
 * @param year Years since 1900 of the date (struct tm tm_year).
 * @param yday Day of the year of the date, 0 to 365 (tm_yday).
 * @param today_year Years since 1900 of today.
 * @param today_yday Day of the year of today.
 * @return 0 for today, 1 for tomorrow, and so on; negative for a past date.
 */
int32_t ui_day_offset(int year, int yday, int today_year, int today_yday);

/**
 * Writes the header of a day section: "TODAY", "TOMORROW · SAT", then the
 * weekday ("MON").
 *
 * @param offset Days from today (ui_day_offset()).
 * @param wday Day of the week of the date, 0 is Sunday (tm_wday).
 * @param buffer Receives the text.
 * @param size Size of buffer; UI_TEXT_SIZE is enough.
 */
void ui_day_label(int32_t offset, int wday, char *buffer, size_t size);

/**
 * Groups the rows of the main list into day sections.
 *
 * @param offsets Day offset of each row, in list order (soonest first).
 * @param count Number of rows.
 * @param starts Receives the first row of each section, then count after the
 *   last section; needs max_sections + 1 entries.
 * @param max_sections Most sections to make; later days join the last one.
 * @return The number of sections; 0 when count is 0.
 */
uint8_t ui_group_days(const int32_t *offsets, uint8_t count, uint8_t *starts,
                      uint8_t max_sections);

/**
 * Writes the countdown pill of a list row: "in 25 min", "in 1 h 55". Minutes
 * round up, as the launcher glance does (ui_glance_subtitle()).
 *
 * @param seconds Seconds from now to the meeting start.
 * @param buffer Receives the text.
 * @param size Size of buffer; UI_TEXT_SIZE is enough.
 * @return false, with an empty buffer, when the meeting starts at or before
 *   now or 24 h or more ahead: the row shows no pill then.
 */
bool ui_countdown_text(int32_t seconds, char *buffer, size_t size);

/**
 * Writes the line under the alarm screen's time: "starts in 1 min",
 * "starting now" (within the first minute of the meeting), "started 3 min
 * ago".
 *
 * @param seconds Seconds from now to the meeting start; negative after it.
 * @param buffer Receives the text.
 * @param size Size of buffer; UI_TEXT_SIZE is enough.
 */
void ui_starts_text(int32_t seconds, char *buffer, size_t size);

/**
 * Writes the line under the end reminder's time: "ends in 5 min", or "ends
 * now" from the end on.
 *
 * @param seconds Seconds from now to the meeting end; minutes round up.
 * @param buffer Receives the text.
 * @param size Size of buffer; UI_TEXT_SIZE is enough.
 */
void ui_ends_text(int32_t seconds, char *buffer, size_t size);

/**
 * Writes the alarm line of a list row: "Alarm 10:59 · 1 min before", or
 * "Alarm 11:00 · at start" for a 0 min lead.
 *
 * @param alarm_clock The alarm time as the watch shows clock times.
 * @param lead_s Seconds from the alarm to the meeting start.
 * @param buffer Receives the text.
 * @param size Size of buffer; UI_TEXT_SIZE is enough.
 */
void ui_alarm_line(const char *alarm_clock, int32_t lead_s, char *buffer, size_t size);

/**
 * Writes the length of one round of a vibration pattern: "15.1 s".
 *
 * @param ms The length in ms; rounded to the nearest tenth of a second.
 * @param buffer Receives the text.
 * @param size Size of buffer; UI_TEXT_SIZE is enough.
 */
void ui_round_text(uint32_t ms, char *buffer, size_t size);

/**
 * Lays out the rhythm bar of a vibration pattern: each "on" step is a block,
 * placed by its start time and scaled so one round fills the width.
 *
 * @param segments On/off durations in ms, starting with on.
 * @param count Number of durations.
 * @param width Width of the bar in pixels.
 * @param spans Receives the blocks, left to right.
 * @param max_spans Size of spans; UI_MAX_SPANS fits every pattern.
 * @return The number of blocks written.
 */
uint8_t ui_rhythm_spans(const uint32_t *segments, size_t count, int16_t width, UiSpan *spans,
                        uint8_t max_spans);

/**
 * Writes the launcher glance subtitle of a meeting: a countdown first, then
 * the title ("in 25 min · Design review"). The countdown is a time_until
 * template, so the launcher counts down by itself; minutes round up, as on
 * the main list. 24 h or more ahead it shows far_text instead of a countdown.
 * The title is escaped for the template and cut, never mid-character, so the
 * subtitle fits UI_GLANCE_SIZE.
 *
 * @param meeting_start The meeting start (unix seconds).
 * @param far_text Text for a meeting 24 h or more ahead ("Fri 9:30 AM").
 * @param title The meeting title.
 * @param buffer Receives the template string.
 * @param size Size of buffer; UI_GLANCE_SIZE.
 */
void ui_glance_subtitle(int32_t meeting_start, const char *far_text, const char *title,
                        char *buffer, size_t size);

/**
 * Picks the look of the alarm screen.
 *
 * @param state The alarm screen state.
 * @param meeting_start The meeting start (unix seconds).
 * @param now The current time (unix seconds).
 * @return For a ringing alarm: UI_LOOK_NOW at or after the meeting start
 *   (this covers a 0 min lead and a snooze ring, which ring at the start),
 *   else UI_LOOK_SOON. The other states map to their own look.
 */
UiLook ui_alarm_look(UiAlarmState state, int32_t meeting_start, int32_t now);
