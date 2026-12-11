#pragma once

#include <pebble.h>

/**
 * Buffer size that fits every text the format functions write.
 */
#define FORMAT_WHEN_SIZE 16

/**
 * Writes the local clock time, in the watch's 12 h or 24 h style
 * ("14:05" or "2:05 PM").
 *
 * @param when Unix seconds.
 * @param buffer Receives the text.
 * @param size Size of buffer; FORMAT_WHEN_SIZE is enough.
 */
void format_clock(time_t when, char *buffer, size_t size);

/**
 * Writes the local clock time, with the short weekday in front when the
 * time is not on the same local day as now ("Fri 14:05").
 *
 * @param when Unix seconds to show.
 * @param now The current time in unix seconds.
 * @param buffer Receives the text.
 * @param size Size of buffer; FORMAT_WHEN_SIZE is enough.
 */
void format_when(time_t when, time_t now, char *buffer, size_t size);
