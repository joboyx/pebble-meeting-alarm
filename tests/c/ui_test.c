/*
 * Host unit tests for the pure screen rules in src/c/ui_logic.c. Built and
 * run by tests/c/Makefile with the system C compiler (no Pebble SDK).
 */
#include <stdio.h>
#include <string.h>

#include "pattern.h"
#include "ui_logic.h"

static int s_failures;
static int s_checks;

#define CHECK(cond)                                               \
  do {                                                            \
    s_checks++;                                                   \
    if (!(cond)) {                                                \
      s_failures++;                                               \
      fprintf(stderr, "%s:%d: FAIL %s\n", __FILE__, __LINE__, #cond); \
    }                                                             \
  } while (0)

#define CHECK_STR(actual, expected)                                                    \
  do {                                                                                 \
    s_checks++;                                                                        \
    if (strcmp((actual), (expected)) != 0) {                                           \
      s_failures++;                                                                    \
      fprintf(stderr, "%s:%d: FAIL got \"%s\", want \"%s\"\n", __FILE__, __LINE__,    \
              (actual), (expected));                                                   \
    }                                                                                  \
  } while (0)

#define CHECK_SPAN(span, want_x, want_w)                                                     \
  do {                                                                                       \
    s_checks++;                                                                              \
    if ((span).x != (want_x) || (span).w != (want_w)) {                                      \
      s_failures++;                                                                          \
      fprintf(stderr, "%s:%d: FAIL span {%d, %d}, want {%d, %d}\n", __FILE__, __LINE__,      \
              (span).x, (span).w, (want_x), (want_w));                                       \
    }                                                                                        \
  } while (0)

// 2026-01-01T00:00:00Z, the same NOW as tests/c/plan_test.c.
#define NOW 1767225600

// Width of a rhythm bar on the Vibrations screen (200 px less 8 px margins).
#define BAR_W 184

static void test_countdown(void) {
  char text[UI_TEXT_SIZE];
  CHECK(ui_countdown_text(1500, text, sizeof(text)));
  CHECK_STR(text, "in 25 min");
  // 24 min 30 s rounds up, as the launcher glance does.
  CHECK(ui_countdown_text(1470, text, sizeof(text)));
  CHECK_STR(text, "in 25 min");
  CHECK(ui_countdown_text(1, text, sizeof(text)));
  CHECK_STR(text, "in 1 min");
  CHECK(ui_countdown_text(6900, text, sizeof(text)));
  CHECK_STR(text, "in 1 h 55");
  CHECK(ui_countdown_text(3600, text, sizeof(text)));
  CHECK_STR(text, "in 1 h 00");
  CHECK(ui_countdown_text(86340, text, sizeof(text)));
  CHECK_STR(text, "in 23 h 59");
  // 23 h 59 min 1 s rounds up to 24 h: no pill, as the glance shows the day instead.
  CHECK(!ui_countdown_text(86341, text, sizeof(text)));
  CHECK_STR(text, "");
  // Started: no pill.
  CHECK(!ui_countdown_text(0, text, sizeof(text)));
  CHECK_STR(text, "");
}

static void test_starts(void) {
  static const struct {
    int32_t seconds;
    const char *want;
  } cases[] = {
    {60, "starts in 1 min"},  {59, "starts in 1 min"},       {61, "starts in 2 min"},
    {3900, "starts in 1 h 05"}, {0, "starting now"},         {-59, "starting now"},
    {-60, "started 1 min ago"}, {-185, "started 3 min ago"},
  };
  CHECK(sizeof(cases) / sizeof(cases[0]) == 8);
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    char text[UI_TEXT_SIZE];
    ui_starts_text(cases[i].seconds, text, sizeof(text));
    CHECK_STR(text, cases[i].want);
  }
}

static void test_alarm_line(void) {
  char text[UI_TEXT_SIZE];
  ui_alarm_line("10:59", 60, text, sizeof(text));
  CHECK_STR(text, "Alarm 10:59 · 1 min before");
  ui_alarm_line("9:20", 600, text, sizeof(text));
  CHECK_STR(text, "Alarm 9:20 · 10 min before");
  ui_alarm_line("11:00", 0, text, sizeof(text));
  CHECK_STR(text, "Alarm 11:00 · at start");
}

static void test_days(void) {
  // Same year; across New Year (2025 has 365 days, 2024 has 366).
  CHECK(ui_day_offset(126, 10, 126, 3) == 7);
  CHECK(ui_day_offset(126, 0, 125, 364) == 1);
  CHECK(ui_day_offset(125, 0, 124, 365) == 1);
  CHECK(ui_day_offset(126, 3, 126, 3) == 0);

  char label[UI_TEXT_SIZE];
  ui_day_label(0, 4, label, sizeof(label));
  CHECK_STR(label, "TODAY");
  ui_day_label(1, 6, label, sizeof(label));
  CHECK_STR(label, "TOMORROW · SAT");
  ui_day_label(3, 1, label, sizeof(label));
  CHECK_STR(label, "MON");
}

static void test_group_days(void) {
  uint8_t starts[UI_MAX_SECTIONS + 1];
  const int32_t offsets[] = {0, 0, 1, 3, 3};
  CHECK(ui_group_days(offsets, 5, starts, UI_MAX_SECTIONS) == 3);
  CHECK(starts[0] == 0 && starts[1] == 2 && starts[2] == 3 && starts[3] == 5);

  CHECK(ui_group_days(offsets, 0, starts, UI_MAX_SECTIONS) == 0);
}

static void test_round_text(void) {
  char text[UI_TEXT_SIZE];
  ui_round_text(pattern_ms(pattern_get(0)), text, sizeof(text));
  CHECK_STR(text, "15.1 s");
  ui_round_text(pattern_ms(pattern_get(1)), text, sizeof(text));
  CHECK_STR(text, "3.5 s");
  ui_round_text(pattern_ms(pattern_get(2)), text, sizeof(text));
  CHECK_STR(text, "1.4 s");
  ui_round_text(pattern_ms(pattern_get(4)), text, sizeof(text));
  CHECK_STR(text, "0.6 s");
}

static void test_rhythm(void) {
  UiSpan spans[UI_MAX_SPANS];
  const Pattern *pulse = pattern_get(1);
  CHECK(ui_rhythm_spans(pulse->segments, pulse->count, BAR_W, spans, UI_MAX_SPANS) == 4);
  CHECK_SPAN(spans[0], 0, 26);
  CHECK_SPAN(spans[1], 53, 26);
  CHECK_SPAN(spans[2], 105, 26);
  CHECK_SPAN(spans[3], 158, 26);

  const Pattern *heartbeat = pattern_get(3);
  CHECK(ui_rhythm_spans(heartbeat->segments, heartbeat->count, BAR_W, spans, UI_MAX_SPANS) == 4);
  CHECK_SPAN(spans[0], 0, 14);
  CHECK_SPAN(spans[1], 29, 21);
  CHECK_SPAN(spans[2], 134, 14);
  CHECK_SPAN(spans[3], 162, 22);

  // Reveille: 62 "on" steps, the last one ends at the right edge.
  const Pattern *reveille = pattern_get(0);
  CHECK(ui_rhythm_spans(reveille->segments, reveille->count, BAR_W, spans, UI_MAX_SPANS) == 62);
  CHECK_SPAN(spans[0], 0, 1);
  CHECK_SPAN(spans[61], 178, 6);

  // Every pattern fits the span buffer.
  for (int32_t id = 0; id < (int32_t)pattern_count(); id++) {
    CHECK((pattern_get(id)->count + 1) / 2 <= UI_MAX_SPANS);
  }
}

static void test_glance(void) {
  char text[UI_GLANCE_SIZE];
  // 25 min ahead: the template counts down from the start + 59 s, so minutes round up.
  ui_glance_subtitle(NOW + 1500, "Thu 12:25 AM", "Budget review", text, sizeof(text));
  CHECK_STR(text,
            "{time_until(1767227159)|format(>=1d:'Thu 12:25 AM',>=1H:'in %fH h %0M',"
            ">=1M:'in %fM min')} · Budget review");

  // Template characters in a title are escaped.
  ui_glance_subtitle(NOW + 1500, "Thu 12:25 AM", "Plan {Q1} \\ ops", text, sizeof(text));
  CHECK_STR(text,
            "{time_until(1767227159)|format(>=1d:'Thu 12:25 AM',>=1H:'in %fH h %0M',"
            ">=1M:'in %fM min')} · Plan \\{Q1} \\\\ ops");

  // A 48-byte title fits whole with the longest day text.
  const char *longest = "Quarterly planning with the whole product team A";
  CHECK(strlen(longest) == 48);
  ui_glance_subtitle(NOW + 1500, "Wed 12:25 PM", longest, text, sizeof(text));
  CHECK(strlen(text) == 142);
  CHECK(strcmp(text + strlen(text) - 48, longest) == 0);

  // Escapes past the 150-byte limit are cut as whole pairs, and a two-byte
  // character is never split: the prefix is 93 bytes, so 57 are left: 20
  // escaped braces (40 bytes) and 8 of the 14 "é" (16 bytes).
  char title[64] = "";
  for (int i = 0; i < 20; i++) {
    strcat(title, "{");
  }
  for (int i = 0; i < 14; i++) {
    strcat(title, "\xc3\xa9");
  }
  ui_glance_subtitle(NOW + 1500, "Thu 9:25 AM", title, text, sizeof(text));
  CHECK(strlen(text) == 149);
  CHECK(strncmp(text + 93, "\\{\\{", 4) == 0);
  CHECK(strcmp(text + 93 + 40, "\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9") == 0);
}

static void test_alarm_look(void) {
  // A 1 min lead rings before the start, then turns to the start look.
  CHECK(ui_alarm_look(UI_ALARM_RINGING, NOW + 60, NOW) == UI_LOOK_SOON);
  CHECK(ui_alarm_look(UI_ALARM_RINGING, NOW + 60, NOW + 59) == UI_LOOK_SOON);
  CHECK(ui_alarm_look(UI_ALARM_RINGING, NOW + 60, NOW + 60) == UI_LOOK_NOW);
  CHECK(ui_alarm_look(UI_ALARM_RINGING, NOW, NOW + 200) == UI_LOOK_NOW);
  CHECK(ui_alarm_look(UI_ALARM_SNOOZED, NOW + 60, NOW) == UI_LOOK_SNOOZED);
  CHECK(ui_alarm_look(UI_ALARM_MISSED, NOW, NOW + 200) == UI_LOOK_MISSED);
  CHECK(ui_alarm_look(UI_ALARM_DISMISSED, NOW + 60, NOW) == UI_LOOK_DONE);
}

static void test_ends(void) {
  char text[UI_TEXT_SIZE];
  ui_ends_text(300, text, sizeof(text));
  CHECK_STR(text, "ends in 5 min");
  // A second after the buzz it still says 5 min.
  ui_ends_text(299, text, sizeof(text));
  CHECK_STR(text, "ends in 5 min");
  ui_ends_text(0, text, sizeof(text));
  CHECK_STR(text, "ends now");
  ui_ends_text(-9, text, sizeof(text));
  CHECK_STR(text, "ends now");
}

int main(void) {
  test_countdown();
  test_starts();
  test_ends();
  test_alarm_line();
  test_days();
  test_group_days();
  test_round_text();
  test_rhythm();
  test_glance();
  test_alarm_look();
  if (s_failures) {
    fprintf(stderr, "ui_test: %d of %d checks failed\n", s_failures, s_checks);
    return 1;
  }
  printf("ui_test: %d checks passed\n", s_checks);
  return 0;
}
