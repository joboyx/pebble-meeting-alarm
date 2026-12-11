#pragma once

#include <pebble.h>

#include "store.h"

/**
 * Called when the ringer stops by itself because the ring limit passed.
 */
typedef void (*RingerTimeoutHandler)(void);

/**
 * Starts ringing: repeats the chosen vibration pattern, with the chosen pause
 * between rounds and the backlight on when chosen, until ringer_stop() or the
 * ring limit. Restarts the ring when it already runs.
 *
 * @param settings The pattern, ring limit, pause and backlight to use; copied.
 * @param on_timeout Called once when the limit stops the ring.
 */
void ringer_start(const AlarmSettings *settings, RingerTimeoutHandler on_timeout);

/**
 * Stops the vibration and the forced backlight. No-op when not ringing.
 */
void ringer_stop(void);

/**
 * Plays one round of a vibration pattern now, once: no repeat, no pause, no
 * backlight. Replaces a preview that still plays.
 *
 * @param pattern The pattern id (pattern.h).
 */
void ringer_preview(int32_t pattern);

/**
 * Stops a preview that still plays.
 */
void ringer_preview_stop(void);
