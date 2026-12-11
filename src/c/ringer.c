#include "ringer.h"

// The ring stops by itself after this long.
#define RING_LIMIT_MS (2 * 60 * 1000)

/*
 * On/off timing (ms) of the system "Reveille" alarm vibe score, the default
 * of the built-in Alarms app. Notes and brakes are expanded to on/off
 * segments and adjacent segments of the same state are merged. The score's
 * per-note strength has no app API, so every "on" runs at full strength.
 */
static const uint32_t REVEILLE_SEGMENTS[] = {
  111, 129, 105, 135, 102, 18, 105, 15, 111, 129, 102, 138, 105, 135, 102, 18, 105, 15, 111, 129,
  102, 138, 105, 135, 102, 18, 105, 15, 111, 129, 105, 135, 222, 258, 105, 135, 111, 129, 105, 135,
  102, 18, 105, 15, 111, 129, 102, 138, 105, 135, 102, 18, 105, 15, 111, 129, 102, 138, 105, 135,
  102, 18, 105, 15, 111, 129, 111, 129, 465, 255, 102, 138, 102, 138, 102, 138, 102, 138, 102, 138,
  220, 260, 102, 138, 102, 138, 102, 138, 105, 135, 102, 138, 105, 135, 462, 258, 102, 138, 102, 138,
  102, 138, 102, 138, 102, 138, 220, 260, 102, 138, 102, 138, 105, 135, 102, 18, 105, 15, 111, 129,
  111, 129, 465,
};

// Silence after the pattern before it repeats: the score's trailing rests
// (495 ms) plus its repeat delay (1500 ms), as the built-in alarm plays it.
#define REPEAT_GAP_MS (495 + 1500)

static AppTimer *s_repeat_timer;
static AppTimer *s_limit_timer;
static RingerTimeoutHandler s_on_timeout;

static uint32_t prv_pattern_ms(void) {
  uint32_t total = 0;
  for (size_t i = 0; i < ARRAY_LENGTH(REVEILLE_SEGMENTS); i++) {
    total += REVEILLE_SEGMENTS[i];
  }
  return total;
}

static void prv_vibrate(void *context) {
  const VibePattern pattern = {
    .durations = REVEILLE_SEGMENTS,
    .num_segments = ARRAY_LENGTH(REVEILLE_SEGMENTS),
  };
  vibes_cancel();
  vibes_enqueue_custom_pattern(pattern);
  s_repeat_timer = app_timer_register(prv_pattern_ms() + REPEAT_GAP_MS, prv_vibrate, NULL);
}

static void prv_limit_reached(void *context) {
  s_limit_timer = NULL;
  ringer_stop();
  s_on_timeout();
}

void ringer_start(RingerTimeoutHandler on_timeout) {
  ringer_stop();
  s_on_timeout = on_timeout;
  light_enable(true);
  prv_vibrate(NULL);
  s_limit_timer = app_timer_register(RING_LIMIT_MS, prv_limit_reached, NULL);
}

void ringer_stop(void) {
  if (!s_repeat_timer) {
    return;
  }
  app_timer_cancel(s_repeat_timer);
  s_repeat_timer = NULL;
  if (s_limit_timer) {
    app_timer_cancel(s_limit_timer);
    s_limit_timer = NULL;
  }
  vibes_cancel();
  light_enable(false);
}
