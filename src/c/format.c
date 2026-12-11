#include "format.h"

void format_clock(time_t when, char *buffer, size_t size) {
  const struct tm *local = localtime(&when);
  strftime(buffer, size, clock_is_24h_style() ? "%H:%M" : "%I:%M %p", local);
  // "09:05 AM" reads as "9:05 AM" in 12 h style.
  if (!clock_is_24h_style() && buffer[0] == '0') {
    memmove(buffer, buffer + 1, strlen(buffer));
  }
}

void format_when(time_t when, time_t now, char *buffer, size_t size) {
  // localtime() returns one shared struct, so copy the day before the next call.
  const int today = localtime(&now)->tm_yday;
  const struct tm *local = localtime(&when);
  if (local->tm_yday == today) {
    format_clock(when, buffer, size);
    return;
  }
  char day[4];
  strftime(day, sizeof(day), "%a", local);
  char clock[FORMAT_WHEN_SIZE];
  format_clock(when, clock, sizeof(clock));
  snprintf(buffer, size, "%s %s", day, clock);
}
