#include "glance.h"

#include "format.h"

// "Next " + time + " " + title fits well under the 150-byte template limit.
#define SUBTITLE_SIZE (5 + FORMAT_WHEN_SIZE + 1 + PLAN_TITLE_SIZE)

static void prv_add_slice(AppGlanceReloadSession *session, const char *subtitle, time_t expires) {
  const AppGlanceSlice slice = {
    .layout = {
      .icon = APP_GLANCE_SLICE_DEFAULT_ICON,
      .subtitle_template_string = subtitle,
    },
    .expiration_time = expires,
  };
  const AppGlanceResult result = app_glance_add_slice(session, slice);
  if (result != APP_GLANCE_RESULT_SUCCESS) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "Glance slice '%s' refused: %d", subtitle, (int)result);
  }
}

static void prv_reload(AppGlanceReloadSession *session, size_t limit, void *context) {
  const Plan *plan = context;
  const time_t now = time(NULL);
  size_t added = 0;
  // Keep the last slot for the "No meetings" slice.
  for (uint8_t i = 0; i < plan->count && added + 1 < limit; i++) {
    const Alarm *alarm = &plan->alarms[i];
    if (alarm->meeting_start <= now) {
      continue;
    }
    char when[FORMAT_WHEN_SIZE];
    format_when(alarm->meeting_start, now, when, sizeof(when));
    char subtitle[SUBTITLE_SIZE];
    snprintf(subtitle, sizeof(subtitle), "Next %s %s", when, alarm->title);
    prv_add_slice(session, subtitle, alarm->meeting_start);
    added++;
  }
  prv_add_slice(session, "No meetings", APP_GLANCE_SLICE_NO_EXPIRATION);
}

void glance_update(const Plan *plan) {
  app_glance_reload(prv_reload, (void *)plan);
}

static void prv_reload_off(AppGlanceReloadSession *session, size_t limit, void *context) {
  prv_add_slice(session, "Alarms off", APP_GLANCE_SLICE_NO_EXPIRATION);
}

void glance_update_off(void) {
  app_glance_reload(prv_reload_off, NULL);
}
