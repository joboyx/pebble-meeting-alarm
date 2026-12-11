/*
 * Host unit tests for the vibration patterns in src/c/pattern.c. Built and
 * run by tests/c/Makefile with the system C compiler (no Pebble SDK).
 */
#include <stdio.h>
#include <string.h>

#include "pattern.h"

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

static void test_ids(void) {
  // The PATTERN id the phone stores is the position in the table.
  static const char *const names[] = {"Reveille", "Pulse", "Jackhammer", "Heartbeat", "Nudge"};
  CHECK(pattern_count() == 5);
  for (int32_t id = 0; id < 5; id++) {
    CHECK(strcmp(pattern_get(id)->name, names[id]) == 0);
  }
  // An id the table does not have rings Reveille.
  CHECK(pattern_get(-1) == pattern_get(0));
  CHECK(pattern_get(5) == pattern_get(0));
}

static void test_firmware_limits(void) {
  for (int32_t id = 0; id < (int32_t)pattern_count(); id++) {
    const Pattern *pattern = pattern_get(id);
    CHECK(pattern->count > 0 && pattern->count <= PATTERN_MAX_SEGMENTS);
    for (size_t i = 0; i < pattern->count; i++) {
      CHECK(pattern->segments[i] > 0 && pattern->segments[i] <= PATTERN_MAX_SEGMENT_MS);
    }
  }
}

static void test_round_length(void) {
  // Reveille: the system score's 15.1 s; Pulse: 4 pulses of 0.5 s with 0.5 s gaps.
  CHECK(pattern_ms(pattern_get(0)) == 15105);
  CHECK(pattern_ms(pattern_get(1)) == 3500);
}

static void test_preview_round(void) {
  // Pulse: its 7 steps of 0.5 s, 3.5 s in all: no pause after the last pulse.
  const PatternRound pulse = pattern_round(1);
  CHECK(pulse.num_segments == 7);
  CHECK(pulse.durations[0] == 500 && pulse.durations[6] == 500);
  CHECK(pulse.ms == 3500);
  // Nudge: tap, 150 ms, tap.
  const PatternRound nudge = pattern_round(4);
  CHECK(nudge.num_segments == 3);
  CHECK(nudge.ms == 550);
  // Reveille: the longest table, still one call within the firmware's step limit.
  const PatternRound reveille = pattern_round(0);
  CHECK(reveille.num_segments == 123);
  CHECK(reveille.ms == 15105);
  // An id the table does not have plays Reveille.
  CHECK(pattern_round(5).num_segments == 123);
}

static void test_rounds_end_on_vibration(void) {
  // Steps alternate on/off from on: an odd count ends on a vibration, so no
  // pause trails a preview or delays the alarm's own pause.
  for (int32_t id = 0; id < (int32_t)pattern_count(); id++) {
    const PatternRound round = pattern_round(id);
    CHECK(round.num_segments <= PATTERN_MAX_SEGMENTS);
    CHECK(round.num_segments % 2 == 1);
  }
}

int main(void) {
  test_ids();
  test_firmware_limits();
  test_round_length();
  test_preview_round();
  test_rounds_end_on_vibration();
  if (s_failures) {
    fprintf(stderr, "pattern_test: %d of %d checks failed\n", s_failures, s_checks);
    return 1;
  }
  printf("pattern_test: %d checks passed\n", s_checks);
  return 0;
}
