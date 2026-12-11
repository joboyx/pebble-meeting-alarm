#pragma once

#include <pebble.h>

/**
 * Pushes the Vibrations screen: the vibration patterns, the one in use
 * marked. Select plays one round of the selected pattern; a long press of
 * Select sends it to the phone and uses it once the phone saved it. Leaving
 * the screen stops a preview that still plays.
 */
void vibration_window_push(void);
