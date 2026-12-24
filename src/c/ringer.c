#include "ringer.h"

#include "pattern.h"

static AppTimer *s_repeat_timer;
static AppTimer *s_limit_timer;
static RingerTimeoutHandler s_on_timeout;
static PatternRound s_round;
static uint32_t s_gap_ms;
static bool s_backlight;

// Replaces any running vibration with one round of a pattern.
static void prv_play(const PatternRound *round) {
  vibes_cancel();
  vibes_enqueue_custom_pattern((VibePattern){
    .durations = round->durations,
    .num_segments = round->num_segments,
  });
}

static void prv_vibrate(void *context) {
  prv_play(&s_round);
  s_repeat_timer = app_timer_register(s_round.ms + s_gap_ms, prv_vibrate, NULL);
}

static void prv_limit_reached(void *context) {
  s_limit_timer = NULL;
  ringer_stop();
  s_on_timeout();
}

void ringer_start(const AlarmSettings *settings, RingerTimeoutHandler on_timeout) {
  ringer_stop();
  s_on_timeout = on_timeout;
  s_round = pattern_round(settings->pattern);
  s_gap_ms = settings->gap_ms;
  s_backlight = settings->backlight;
  if (s_backlight) {
    light_enable(true);
  }
  prv_vibrate(NULL);
  s_limit_timer = app_timer_register(settings->ring_s * 1000, prv_limit_reached, NULL);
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
  if (s_backlight) {
    light_enable(false);
  }
}

bool ringer_is_ringing(void) {
  return s_repeat_timer != NULL;
}

void ringer_end_buzz(void) {
  AlarmSettings settings;
  store_load_settings(&settings);
  vibes_double_pulse();
  if (settings.backlight) {
    light_enable_interaction();
  }
}

void ringer_preview(int32_t pattern) {
  const PatternRound round = pattern_round(pattern);
  prv_play(&round);
  APP_LOG(APP_LOG_LEVEL_INFO, "Vibe preview: pattern %ld, %lu steps, %lu ms", (long)pattern,
          (unsigned long)round.num_segments, (unsigned long)round.ms);
}

void ringer_preview_stop(void) {
  vibes_cancel();
}
