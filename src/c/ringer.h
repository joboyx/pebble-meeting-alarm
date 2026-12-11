#pragma once

#include <pebble.h>

/**
 * Called when the ringer stops by itself because the ring limit passed.
 */
typedef void (*RingerTimeoutHandler)(void);

/**
 * Starts ringing: repeats the alarm vibration with the backlight on until
 * ringer_stop() or the 2-minute limit. Restarts the ring when it already runs.
 *
 * @param on_timeout Called once when the limit stops the ring.
 */
void ringer_start(RingerTimeoutHandler on_timeout);

/**
 * Stops the vibration and the forced backlight. No-op when not ringing.
 */
void ringer_stop(void);
