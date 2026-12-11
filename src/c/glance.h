#pragma once

#include <pebble.h>

#include "plan.h"

/**
 * Rewrites the launcher glance from a committed plan: one slice per upcoming
 * meeting that expires when the meeting starts, then a final "No meetings"
 * slice. A slice counts down by itself ("in 25 min · Team standup"); 24 h or
 * more ahead it shows the day and time instead ("Fri 14:05 · Team standup").
 *
 * @param plan The committed plan.
 */
void glance_update(const Plan *plan);

/**
 * Rewrites the launcher glance to one "Alarms off" slice.
 */
void glance_update_off(void);
