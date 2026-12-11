#pragma once

#include <pebble.h>

#include "plan.h"

/**
 * Rewrites the launcher glance from a committed plan: one slice per upcoming
 * meeting ("Next 14:05 Standup") that expires when the meeting starts, then
 * a final "No meetings" slice.
 *
 * @param plan The committed plan.
 */
void glance_update(const Plan *plan);

/**
 * Rewrites the launcher glance to one "Alarms off" slice.
 */
void glance_update_off(void);
