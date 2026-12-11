#include "plan.h"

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

time_t plan_fallback_refresh_time(const Plan *plan, time_t now) {
  time_t refresh_time = now + PLAN_FALLBACK_REFRESH_DELAY_S;
  // Alarms are sorted, so one forward pass settles every conflict (as in plan.js).
  for (uint8_t i = 0; i < plan->count; i++) {
    const time_t alarm_time = plan->alarms[i].alarm_time;
    const time_t gap = refresh_time > alarm_time ? refresh_time - alarm_time
                                                 : alarm_time - refresh_time;
    if (gap < PLAN_WAKEUP_WINDOW_S) {
      refresh_time = alarm_time + PLAN_WAKEUP_WINDOW_S;
    }
  }
  return refresh_time;
}
