#include "ui_logic.h"

#include <stdio.h>
#include <string.h>

#define MIN_S 60
#define DAY_MIN (24 * 60)

// "Sun" .. "Sat" in upper case for section headers, indexed by tm_wday.
static const char *const WEEKDAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

// Minutes left, rounded up: 1 s to 60 s is 1 min.
static int32_t prv_minutes_up(int32_t seconds) {
  return (seconds + MIN_S - 1) / MIN_S;
}

// "25 min", "1 h 55".
static void prv_duration(int32_t minutes, char *buffer, size_t size) {
  if (minutes < 60) {
    snprintf(buffer, size, "%ld min", (long)minutes);
  } else {
    snprintf(buffer, size, "%ld h %02ld", (long)(minutes / 60), (long)(minutes % 60));
  }
}

static bool prv_leap(int year) {
  const int y = year + 1900;
  return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

int32_t ui_day_offset(int year, int yday, int today_year, int today_yday) {
  int32_t offset = yday - today_yday;
  for (int y = today_year; y < year; y++) {
    offset += prv_leap(y) ? 366 : 365;
  }
  for (int y = year; y < today_year; y++) {
    offset -= prv_leap(y) ? 366 : 365;
  }
  return offset;
}

void ui_day_label(int32_t offset, int wday, char *buffer, size_t size) {
  if (offset == 0) {
    snprintf(buffer, size, "TODAY");
  } else if (offset == 1) {
    snprintf(buffer, size, "TOMORROW · %s", WEEKDAYS[wday]);
  } else {
    snprintf(buffer, size, "%s", WEEKDAYS[wday]);
  }
}

uint8_t ui_group_days(const int32_t *offsets, uint8_t count, uint8_t *starts,
                      uint8_t max_sections) {
  uint8_t sections = 0;
  for (uint8_t i = 0; i < count; i++) {
    if (i == 0 || (offsets[i] != offsets[i - 1] && sections < max_sections)) {
      starts[sections++] = i;
    }
  }
  starts[sections] = count;
  return sections;
}

bool ui_countdown_text(int32_t seconds, char *buffer, size_t size) {
  const int32_t minutes = prv_minutes_up(seconds);
  if (seconds <= 0 || minutes >= DAY_MIN) {
    buffer[0] = '\0';
    return false;
  }
  char duration[UI_TEXT_SIZE];
  prv_duration(minutes, duration, sizeof(duration));
  snprintf(buffer, size, "in %s", duration);
  return true;
}

void ui_starts_text(int32_t seconds, char *buffer, size_t size) {
  if (seconds > 0) {
    char duration[UI_TEXT_SIZE];
    prv_duration(prv_minutes_up(seconds), duration, sizeof(duration));
    snprintf(buffer, size, "starts in %s", duration);
  } else if (seconds > -MIN_S) {
    snprintf(buffer, size, "starting now");
  } else {
    snprintf(buffer, size, "started %ld min ago", (long)(-seconds / MIN_S));
  }
}

void ui_ends_text(int32_t seconds, char *buffer, size_t size) {
  if (seconds <= 0) {
    snprintf(buffer, size, "ends now");
    return;
  }
  char duration[UI_TEXT_SIZE];
  prv_duration(prv_minutes_up(seconds), duration, sizeof(duration));
  snprintf(buffer, size, "ends in %s", duration);
}

void ui_alarm_line(const char *alarm_clock, int32_t lead_s, char *buffer, size_t size) {
  if (lead_s <= 0) {
    snprintf(buffer, size, "Alarm %s · at start", alarm_clock);
  } else {
    snprintf(buffer, size, "Alarm %s · %ld min before", alarm_clock, (long)(lead_s / MIN_S));
  }
}

void ui_round_text(uint32_t ms, char *buffer, size_t size) {
  const uint32_t tenths = (ms + 50) / 100;
  snprintf(buffer, size, "%lu.%lu s", (unsigned long)(tenths / 10), (unsigned long)(tenths % 10));
}

// Pixel of a time in the round, rounded to the nearest pixel.
static int16_t prv_px(uint32_t t, uint32_t total, int16_t width) {
  return (int16_t)((t * (uint32_t)width + total / 2) / total);
}

uint8_t ui_rhythm_spans(const uint32_t *segments, size_t count, int16_t width, UiSpan *spans,
                        uint8_t max_spans) {
  uint32_t total = 0;
  for (size_t i = 0; i < count; i++) {
    total += segments[i];
  }
  uint8_t n = 0;
  uint32_t t = 0;
  for (size_t i = 0; i < count && n < max_spans; i++) {
    if (i % 2 == 0) {
      const int16_t x0 = prv_px(t, total, width);
      const int16_t x1 = prv_px(t + segments[i], total, width);
      spans[n++] = (UiSpan){.x = x0, .w = (int16_t)(x1 - x0)};
    }
    t += segments[i];
  }
  return n;
}

// Bytes of the UTF-8 character that starts with this byte.
static size_t prv_utf8_len(unsigned char lead) {
  if (lead >= 0xf0) {
    return 4;
  }
  if (lead >= 0xe0) {
    return 3;
  }
  if (lead >= 0xc0) {
    return 2;
  }
  return 1;
}

void ui_glance_subtitle(int32_t meeting_start, const char *far_text, const char *title,
                        char *buffer, size_t size) {
  /*
   * time_until() truncates to whole minutes; counting to the start + 59 s
   * rounds up instead, like ui_countdown_text(). The slice expires at the
   * meeting start, before the template runs out of cases.
   */
  int used = snprintf(buffer, size,
                      "{time_until(%ld)|format(>=1d:'%s',>=1H:'in %%fH h %%0M',"
                      ">=1M:'in %%fM min')} · ",
                      (long)(meeting_start + MIN_S - 1), far_text);
  if (used < 0 || (size_t)used >= size) {
    buffer[0] = '\0';
    return;
  }
  size_t out = (size_t)used;
  // The title is plain text: "{" opens a template and "\" escapes.
  for (const char *p = title; *p;) {
    const bool escape = *p == '{' || *p == '\\';
    const size_t len = escape ? 1 : prv_utf8_len((unsigned char)*p);
    const size_t need = len + (escape ? 1 : 0);
    if (out + need >= size) {
      break;
    }
    if (escape) {
      buffer[out++] = '\\';
    }
    memcpy(buffer + out, p, len);
    out += len;
    p += len;
  }
  buffer[out] = '\0';
}

UiLook ui_alarm_look(UiAlarmState state, int32_t meeting_start, int32_t now) {
  switch (state) {
    case UI_ALARM_RINGING: return now >= meeting_start ? UI_LOOK_NOW : UI_LOOK_SOON;
    case UI_ALARM_MISSED: return UI_LOOK_MISSED;
    case UI_ALARM_SNOOZED: return UI_LOOK_SNOOZED;
    case UI_ALARM_DISMISSED: return UI_LOOK_DONE;
  }
  return UI_LOOK_DONE;
}
