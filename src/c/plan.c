#include "plan.h"

static time_t prv_gap(time_t a, time_t b) {
  return a > b ? a - b : b - a;
}

static bool prv_due_soon(time_t wakeup_time, time_t now) {
  return wakeup_time >= now && wakeup_time <= now + PLAN_HOLD_S;
}

bool plan_must_hold(const Plan *plan, time_t snooze_time, time_t now) {
  for (uint8_t i = 0; i < plan->count; i++) {
    if (prv_due_soon(plan->alarms[i].alarm_time, now)) {
      return true;
    }
  }
  return prv_due_soon(snooze_time, now);
}

void plan_rung_add(RungLog *log, int32_t meeting_start) {
  for (size_t i = PLAN_MAX_ALARMS - 1; i > 0; i--) {
    log->starts[i] = log->starts[i - 1];
  }
  log->starts[0] = meeting_start;
}

bool plan_is_repeat(const RungLog *log, const Alarm *alarm) {
  if (alarm->is_end || alarm->alarm_time < alarm->meeting_start) {
    return false;
  }
  for (size_t i = 0; i < PLAN_MAX_ALARMS; i++) {
    if (log->starts[i] == alarm->meeting_start) {
      return true;
    }
  }
  return false;
}

bool plan_end_is_covered(const Plan *plan, const RungLog *log, time_t snooze_time,
                         const Alarm *alarm) {
  if (!alarm->is_end) {
    return false;
  }
  if (snooze_time && prv_gap(alarm->alarm_time, snooze_time) <= PLAN_WAKEUP_WINDOW_S) {
    return true;
  }
  for (uint8_t i = 0; i < plan->count; i++) {
    const Alarm *other = &plan->alarms[i];
    if (!other->is_end && !plan_is_repeat(log, other) &&
        prv_gap(alarm->alarm_time, other->alarm_time) <= PLAN_WAKEUP_WINDOW_S) {
      return true;
    }
  }
  return false;
}

bool plan_end_blocks_snooze(const Plan *plan, time_t snooze_time, time_t now) {
  for (uint8_t i = 0; i < plan->count; i++) {
    const Alarm *alarm = &plan->alarms[i];
    if (alarm->is_end && alarm->alarm_time > now &&
        prv_gap(snooze_time, alarm->alarm_time) < PLAN_WAKEUP_WINDOW_S) {
      return true;
    }
  }
  return false;
}

bool plan_is_complete(uint32_t received_mask, int32_t count) {
  if (count < 0 || count > PLAN_MAX_ALARMS) {
    return false;
  }
  const uint32_t needed = (1u << count) - 1;
  return (received_mask & needed) == needed;
}

const Alarm *plan_alarm_for_cookie(const Plan *plan, int32_t cookie) {
  if (cookie < 0 || cookie >= plan->count) {
    return NULL;
  }
  return &plan->alarms[cookie];
}

time_t plan_clear_refresh_time(const Plan *plan, time_t refresh_time, time_t snooze_time) {
  // Each move goes past one busy time, so the loop ends after a few passes.
  bool moved = true;
  while (moved) {
    moved = false;
    for (uint8_t i = 0; i < plan->count; i++) {
      const time_t busy[] = {plan->alarms[i].alarm_time, plan->alarms[i].meeting_start};
      for (size_t k = 0; k < 2; k++) {
        if (prv_gap(refresh_time, busy[k]) < PLAN_WAKEUP_WINDOW_S) {
          refresh_time = busy[k] + PLAN_WAKEUP_WINDOW_S;
          moved = true;
        }
      }
    }
    if (snooze_time && prv_gap(refresh_time, snooze_time) < PLAN_WAKEUP_WINDOW_S) {
      refresh_time = snooze_time + PLAN_WAKEUP_WINDOW_S;
      moved = true;
    }
  }
  return refresh_time;
}

time_t plan_fallback_refresh_time(const Plan *plan, time_t now, time_t snooze_time) {
  return plan_clear_refresh_time(plan, now + PLAN_FALLBACK_REFRESH_DELAY_S, snooze_time);
}

time_t plan_snooze_time(const Alarm *alarm, time_t now) {
  if (alarm->alarm_time >= alarm->meeting_start ||
      alarm->meeting_start <= now + PLAN_WAKEUP_MIN_DELAY_S) {
    return 0;
  }
  return alarm->meeting_start;
}

bool plan_snooze_offered(time_t snooze_time, time_t now) {
  return snooze_time > now + PLAN_WAKEUP_MIN_DELAY_S;
}

PlanSnooze plan_snooze_check(const Plan *plan, time_t snooze_time, time_t pending_snooze_time,
                             time_t now) {
  if (!plan_snooze_offered(snooze_time, now)) {
    return PLAN_SNOOZE_NONE;
  }
  // The app keeps one snoozed alarm: a second snooze would overwrite it.
  if (pending_snooze_time > now) {
    return PLAN_SNOOZE_REFUSED;
  }
  for (uint8_t i = 0; i < plan->count; i++) {
    if (plan->alarms[i].is_end) {
      continue;
    }
    const time_t alarm_time = plan->alarms[i].alarm_time;
    // An alarm at or before now already rang: its wakeup is gone.
    if (alarm_time > now && prv_gap(snooze_time, alarm_time) < PLAN_WAKEUP_WINDOW_S) {
      return PLAN_SNOOZE_REFUSED;
    }
  }
  if (plan->refresh_time > now && prv_gap(snooze_time, plan->refresh_time) < PLAN_WAKEUP_WINDOW_S) {
    return PLAN_SNOOZE_REFUSED;
  }
  return PLAN_SNOOZE_OK;
}
