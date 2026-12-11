#include "ringer.h"

#include "pattern.h"

static AppTimer *s_repeat_timer;
static AppTimer *s_limit_timer;
static RingerTimeoutHandler s_on_timeout;
static const Pattern *s_pattern;
static uint32_t s_gap_ms;
static bool s_backlight;

static void prv_vibrate(void *context) {
  const VibePattern pattern = {
    .durations = s_pattern->segments,
    .num_segments = s_pattern->count,
  };
  vibes_cancel();
  vibes_enqueue_custom_pattern(pattern);
  s_repeat_timer = app_timer_register(pattern_ms(s_pattern) + s_gap_ms, prv_vibrate, NULL);
}

static void prv_limit_reached(void *context) {
  s_limit_timer = NULL;
  ringer_stop();
  s_on_timeout();
}

void ringer_start(const AlarmSettings *settings, RingerTimeoutHandler on_timeout) {
  ringer_stop();
  s_on_timeout = on_timeout;
  s_pattern = pattern_get(settings->pattern);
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
