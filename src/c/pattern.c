#include "pattern.h"

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

/*
 * Each table is "static const uint32_t <NAME>[] = {...};" and PATTERNS lists
 * them as {"<Name>", <NAME>, COUNT_OF(<NAME>)}: scripts/build-settings-page.js
 * reads both from this file to draw the patterns in the settings page. The
 * position in PATTERNS is the PATTERN id that the phone stores, so add new
 * patterns at the end only.
 */

/*
 * On/off timing (ms) of the system "Reveille" alarm vibe score, the default
 * of the built-in Alarms app. Notes and brakes are expanded to on/off
 * segments and adjacent segments of the same state are merged. The score's
 * per-note strength has no app API, so every "on" runs at full strength.
 * The timings come from the PebbleOS firmware (Apache License 2.0).
 */
static const uint32_t REVEILLE[] = {
  111, 129, 105, 135, 102, 18, 105, 15, 111, 129, 102, 138, 105, 135, 102, 18, 105, 15, 111, 129,
  102, 138, 105, 135, 102, 18, 105, 15, 111, 129, 105, 135, 222, 258, 105, 135, 111, 129, 105, 135,
  102, 18, 105, 15, 111, 129, 102, 138, 105, 135, 102, 18, 105, 15, 111, 129, 102, 138, 105, 135,
  102, 18, 105, 15, 111, 129, 111, 129, 465, 255, 102, 138, 102, 138, 102, 138, 102, 138, 102, 138,
  220, 260, 102, 138, 102, 138, 102, 138, 105, 135, 102, 138, 105, 135, 462, 258, 102, 138, 102, 138,
  102, 138, 102, 138, 102, 138, 220, 260, 102, 138, 102, 138, 105, 135, 102, 18, 105, 15, 111, 129,
  111, 129, 465,
};

// Four even half-second pulses.
static const uint32_t PULSE[] = {500, 500, 500, 500, 500, 500, 500};

// Twelve fast hits.
static const uint32_t JACKHAMMER[] = {
  80, 40, 80, 40, 80, 40, 80, 40, 80, 40, 80, 40, 80, 40, 80, 40, 80, 40, 80, 40, 80, 40, 80,
};

// Two "lub-dub" beats.
static const uint32_t HEARTBEAT[] = {120, 120, 180, 700, 120, 120, 180};

// Two short taps.
static const uint32_t NUDGE[] = {200, 150, 200};

static const Pattern PATTERNS[] = {
  {"Reveille", REVEILLE, COUNT_OF(REVEILLE)},
  {"Pulse", PULSE, COUNT_OF(PULSE)},
  {"Jackhammer", JACKHAMMER, COUNT_OF(JACKHAMMER)},
  {"Heartbeat", HEARTBEAT, COUNT_OF(HEARTBEAT)},
  {"Nudge", NUDGE, COUNT_OF(NUDGE)},
};

size_t pattern_count(void) {
  return COUNT_OF(PATTERNS);
}

const Pattern *pattern_get(int32_t id) {
  if (id < 0 || (size_t)id >= COUNT_OF(PATTERNS)) {
    return &PATTERNS[0];
  }
  return &PATTERNS[id];
}

uint32_t pattern_ms(const Pattern *pattern) {
  uint32_t total = 0;
  for (size_t i = 0; i < pattern->count; i++) {
    total += pattern->segments[i];
  }
  return total;
}

PatternRound pattern_round(int32_t id) {
  const Pattern *pattern = pattern_get(id);
  return (PatternRound){
    .durations = pattern->segments,
    .num_segments = (uint32_t)pattern->count,
    .ms = pattern_ms(pattern),
  };
}
