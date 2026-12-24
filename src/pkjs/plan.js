'use strict';

/*
 * Pure alarm planner. It turns calendar events and the user's settings into
 * the wakeup plan that the watch stores and schedules. No Pebble globals:
 * Node tests load it directly, and the build inlines it into the settings
 * page, so the page's dry run runs this same code.
 * ES5 syntax on purpose, to match what the PebbleKit JS runtime accepts.
 */

// The Wakeup API refuses a time that passed. No wakeup is planned within 30 s
// of now, so its time cannot pass while the plan travels to the watch.
var WAKEUP_MIN_DELAY_S = 30;
// Wakeup API: each wakeup blocks a one-minute window on either side.
var WAKEUP_WINDOW_S = 60;
// Wakeup API allows 8 wakeups per app: 6 alarms, 1 snooze and 1 refresh.
var MAX_ALARMS = 6;
// The watch stores titles in a 49-byte buffer (48 bytes plus the terminator).
var TITLE_MAX_BYTES = 48;
// A calendar event can have an empty title; the alarm still needs a label.
var UNTITLED = 'Meeting';
var DAY_S = 24 * 60 * 60;

/**
 * The `endLeadS` setting that turns the end reminder off.
 */
var END_REMINDER_OFF = -1;

/**
 * Settings that the settings page returns and the phone saves. A missing key
 * keeps its default, so a phone with no saved settings plans with these.
 * `endLeadS` is how long before a meeting's end the end reminder comes: 0 is
 * at the end, END_REMINDER_OFF is no reminder. `pattern` is the index of a
 * vibration in the watch's pattern table (src/c/pattern.c; 0 is Reveille). An
 * `activeEnd` at or before `activeStart` crosses midnight.
 */
var DEFAULT_SETTINGS = {
  enabled: true,
  mutedCalendars: [],
  leadS: 60,
  endLeadS: END_REMINDER_OFF,
  skipAllDay: true,
  pattern: 0,
  ringS: 120,
  gapMs: 2000,
  backlight: true,
  snooze: true,
  activeStart: '08:00',
  activeEnd: '17:00',
  activeEveryS: 60 * 60,
  outsideEveryS: 3 * 60 * 60
};

/**
 * Why the dry run gives an event no alarm of its own. An event with no
 * reason rings.
 */
var SKIP_REASON = {
  MUTED: 'muted',
  ALL_DAY: 'allDay',
  TOO_SOON: 'tooSoon',
  SAME_MINUTE: 'sameMinute',
  FULL: 'full',
  TOO_CLOSE: 'tooClose'
};

/**
 * Fills each missing setting with its default.
 *
 * @param {Object} [settings] - Saved settings; may lack keys or be null.
 * @returns {Object} A new object with every key of DEFAULT_SETTINGS.
 */
function settingsWithDefaults(settings) {
  var result = {};
  Object.keys(DEFAULT_SETTINGS).forEach(function (key) {
    var value = settings ? settings[key] : undefined;
    result[key] = value === undefined || value === null ? DEFAULT_SETTINGS[key] : value;
  });
  return result;
}

/**
 * Returns the UTF-8 byte count of one UTF-16 code unit sequence.
 * A surrogate pair is one 4-byte character; a lone surrogate is sent as
 * U+FFFD, which is 3 bytes.
 */
function utf8Bytes(code, isPair) {
  if (isPair) return 4;
  if (code < 0x80) return 1;
  if (code < 0x800) return 2;
  return 3;
}

/**
 * Cuts text to at most maxBytes of UTF-8 without splitting a character.
 *
 * @param {string} text - Text to cut.
 * @param {number} maxBytes - Largest UTF-8 byte count allowed.
 * @returns {string} The longest prefix of text that fits in maxBytes.
 */
function truncateUtf8(text, maxBytes) {
  var out = '';
  var used = 0;
  var i = 0;
  while (i < text.length) {
    var code = text.charCodeAt(i);
    var next = i + 1 < text.length ? text.charCodeAt(i + 1) : 0;
    var isPair = code >= 0xD800 && code <= 0xDBFF && next >= 0xDC00 && next <= 0xDFFF;
    var bytes = utf8Bytes(code, isPair);
    if (used + bytes > maxBytes) break;
    var width = isPair ? 2 : 1;
    out += text.substr(i, width);
    used += bytes;
    i += width;
  }
  return out;
}

/**
 * Builds the alarm title for a group of meetings that start in the same
 * minute: the first title plus " +N" for the N other meetings. The first
 * title is cut so that the whole result fits in TITLE_MAX_BYTES and the
 * " +N" suffix always stays visible.
 */
function groupTitle(group) {
  var base = group.title.trim() || UNTITLED;
  var suffix = group.extra > 0 ? ' +' + group.extra : '';
  return truncateUtf8(base, TITLE_MAX_BYTES - suffix.length) + suffix;
}

/**
 * Reads "HH:MM" as seconds after midnight.
 */
function clockSeconds(text) {
  var parts = String(text).split(':');
  return Number(parts[0]) * 3600 + (Number(parts[1]) || 0) * 60;
}

/**
 * Lists the sync slots of one day as seconds after the start of active
 * hours: every activeEveryS inside active hours, then every outsideEveryS
 * from the end of active hours until the next start.
 */
function syncSlots(settings) {
  var activeS = (clockSeconds(settings.activeEnd) - clockSeconds(settings.activeStart) + DAY_S) % DAY_S || DAY_S;
  var slots = { active: [], outside: [] };
  var t;
  for (t = 0; t < activeS; t += settings.activeEveryS) slots.active.push(t);
  for (t = activeS; t < DAY_S; t += settings.outsideEveryS) slots.outside.push(t);
  return slots;
}

/**
 * Counts the syncs of one day; each sync opens the watch app for a moment.
 *
 * @param {Object} [settings] - Saved settings; missing keys use the defaults.
 * @returns {{active: number, outside: number}} Syncs inside and outside
 *   active hours.
 */
function syncsPerDay(settings) {
  var slots = syncSlots(settingsWithDefaults(settings));
  return { active: slots.active.length, outside: slots.outside.length };
}

/**
 * Picks the next sync time on the local clock: the first sync slot more than
 * 30 s after now (WAKEUP_MIN_DELAY_S).
 *
 * @param {number} now - Current time in unix seconds.
 * @param {Object} [settings] - Saved settings; missing keys use the defaults.
 * @param {number} [utcOffsetS] - Local time minus UTC, in seconds (UTC+8 is
 *   28800). Default 0.
 * @returns {number} Unix seconds of the next sync slot.
 */
function nextSyncTime(now, settings, utcOffsetS) {
  var s = settingsWithDefaults(settings);
  var offset = utcOffsetS || 0;
  var local = Math.floor(now) + offset;
  var start = clockSeconds(s.activeStart);
  // The latest start of active hours at or before now, in local seconds.
  var cycle = Math.floor((local - start) / DAY_S) * DAY_S + start;
  var slots = syncSlots(s);
  var all = slots.active.concat(slots.outside);
  // Ends within two cycles: now lies in the first one, and slot 0 always exists.
  for (var day = 0; ; day += 1) {
    for (var i = 0; i < all.length; i += 1) {
      var t = cycle + day * DAY_S + all[i];
      if (t > local + WAKEUP_MIN_DELAY_S) return t - offset;
    }
  }
}

/**
 * Lists the calendars the settings page offers: each calendar name seen in
 * the events, in the order first seen, then each muted name not seen.
 *
 * @param {Array<{calendar: string}>} events - Calendar events.
 * @param {Array<string>} mutedCalendars - Names of the calendars that are off.
 * @returns {Array<{name: string, count: number, muted: boolean}>} Calendars
 *   with their event count.
 */
function calendarList(events, mutedCalendars) {
  var list = [];
  var byName = {};
  function entry(name) {
    if (!Object.prototype.hasOwnProperty.call(byName, name)) {
      byName[name] = { name: name, count: 0, muted: mutedCalendars.indexOf(name) !== -1 };
      list.push(byName[name]);
    }
    return byName[name];
  }
  events.forEach(function (event) {
    entry(String(event.calendar)).count += 1;
  });
  mutedCalendars.forEach(entry);
  return list;
}

/**
 * Lists the end reminders of the events, soonest first.
 *
 * - None for a muted calendar, an all-day event, a reminder within 30 s of
 *   now or before, and one at or before the meeting's own start.
 * - Meetings that end in the same minute share one reminder, titled
 *   "<first title> +N".
 * - None within 60 s of the lead time of a kept meeting: that start alarm
 *   already marks the moment. This also holds once the lead time passed, as
 *   the meeting rang then. A late alarm rings at the start instead; the watch
 *   knows whether it rings, so the watch settles that conflict.
 */
function endReminders(rows, startGroups, settings, latestTooSoon) {
  var reminders = [];
  if (settings.endLeadS === END_REMINDER_OFF) return reminders;
  var last = null;
  rows
    .filter(function (row) {
      var time = row.end - settings.endLeadS;
      return row.reason !== SKIP_REASON.MUTED && !row.allDay && time > latestTooSoon && time > row.start;
    })
    .sort(function (a, b) { return a.end - b.end || a.order - b.order; })
    .forEach(function (row) {
      var time = row.end - settings.endLeadS;
      if (last && Math.floor(last.end / 60) === Math.floor(row.end / 60)) {
        last.extra += 1;
        return;
      }
      var clear = startGroups.every(function (group) {
        return Math.abs(group.start - settings.leadS - time) > WAKEUP_WINDOW_S;
      });
      if (!clear || (last && time - last.alarmTime < WAKEUP_WINDOW_S)) return;
      last = { end: row.end, title: row.title, extra: 0, row: row, alarmTime: time };
      reminders.push(last);
    });
  return reminders;
}

/**
 * Shares the 6 alarm slots: start alarms first, end reminders in the slots
 * they leave. When the start alarms need every slot, the soonest end reminder
 * still takes the 6th one if it comes before the 5th start alarm: else a full
 * day would never have one. A sync before the 6th start alarm, at the latest
 * the refresh after the 5th, brings it back; that needs the phone.
 */
function fillSlots(starts, ends) {
  var room = MAX_ALARMS;
  if (starts.length >= MAX_ALARMS && ends.length &&
      ends[0].alarmTime < starts[MAX_ALARMS - 2].alarmTime) {
    room -= 1;
  }
  var keptStarts = starts.slice(0, room);
  return { starts: keptStarts, ends: ends.slice(0, MAX_ALARMS - keptStarts.length) };
}

/**
 * Plans the alarms and tells, for each event, whether it rings and why not.
 *
 * Rules:
 * - Events of a muted calendar are dropped; all-day events too when
 *   skipAllDay is on.
 * - Events that start at or before now + 30 s are dropped: no wakeup is
 *   planned that close.
 * - An event rings leadS before its start. When that time is at or before
 *   now + 30 s (a meeting added or moved late), it rings at its start
 *   instead. The phone does not know what rang: the watch leaves this late
 *   alarm out when the meeting already rang.
 * - Events that start in the same minute become one alarm titled
 *   "<first title> +N".
 * - Alarms are at least 60 s apart: an alarm less than 60 s from a kept one
 *   is dropped. Alarms on time are kept first, in time order, then the late
 *   ones, so a late alarm never takes the place of one on time.
 * - The first 6 alarms are kept; the watch keeps 1 wakeup for a snooze and 1
 *   for the refresh.
 * - With endLeadS on, end reminders take alarm slots too (endReminders,
 *   fillSlots).
 * - refreshTime is the next sync slot (nextSyncTime), or the last alarm +
 *   60 s when 6 alarms were kept and that is sooner. It then moves forward
 *   until it is at least 60 s from every alarm time and meeting start, so a
 *   snooze to a meeting start never collides with it.
 *
 * @param {Array<{title: string, start: number, end: number, allDay: boolean,
 *   calendar: string}>} events - Calendar events; start and end are in unix seconds.
 * @param {number} now - Current time in unix seconds.
 * @param {Object} [settings] - Saved settings; missing keys use the defaults.
 * @param {number} [utcOffsetS] - Local time minus UTC, in seconds. Default 0.
 * @returns {{rows: Array<{title: string, start: number, allDay: boolean, calendar: string,
 *   reason: (string|null), alarmTime: (number|null), alarmTitle: (string|null),
 *   late: boolean, endReminderTime: (number|null)}>,
 *   alarms: Array<{alarmTime: number, meetingStart: (number|undefined),
 *   meetingEnd: (number|undefined), title: string}>,
 *   refreshTime: number}} One row per event in start order (reason is a
 *   SKIP_REASON value, null when it rings; late when it rings at the start
 *   because its lead time passed), and the plan. An alarm with meetingEnd is
 *   an end reminder; every other alarm has meetingStart.
 */
function dryRun(events, now, settings, utcOffsetS) {
  var s = settingsWithDefaults(settings);
  var current = Math.floor(now);
  // No wakeup at or before this time.
  var latestTooSoon = current + WAKEUP_MIN_DELAY_S;

  var rows = events
    .map(function (event, order) {
      return {
        title: String(event.title || ''),
        start: Math.floor(Number(event.start)),
        end: Math.floor(Number(event.end)),
        allDay: !!event.allDay,
        calendar: String(event.calendar === undefined ? '' : event.calendar),
        order: order
      };
    })
    .sort(function (a, b) {
      return a.start - b.start || a.order - b.order;
    });

  var groups = [];
  var group = null;
  rows.forEach(function (row) {
    row.reason = null;
    row.alarmTime = null;
    row.late = false;
    if (s.mutedCalendars.indexOf(row.calendar) !== -1) {
      row.reason = SKIP_REASON.MUTED;
    } else if (row.allDay && s.skipAllDay) {
      row.reason = SKIP_REASON.ALL_DAY;
    } else if (row.start <= latestTooSoon) {
      row.reason = SKIP_REASON.TOO_SOON;
    } else if (group && Math.floor(group.start / 60) === Math.floor(row.start / 60)) {
      group.extra += 1;
      row.reason = SKIP_REASON.SAME_MINUTE;
    } else {
      var onTime = row.start - s.leadS;
      var late = onTime <= latestTooSoon;
      group = {
        start: row.start, title: row.title, extra: 0, row: row,
        late: late, alarmTime: late ? row.start : onTime
      };
      groups.push(group);
    }
  });

  var kept = [];
  function keepIfClear(candidate) {
    var clear = kept.every(function (other) {
      return Math.abs(other.alarmTime - candidate.alarmTime) >= WAKEUP_WINDOW_S;
    });
    if (clear) kept.push(candidate);
    else candidate.row.reason = SKIP_REASON.TOO_CLOSE;
  }
  groups.filter(function (g) { return !g.late; }).forEach(keepIfClear);
  groups.filter(function (g) { return g.late; }).forEach(keepIfClear);
  kept.sort(function (a, b) { return a.alarmTime - b.alarmTime; });
  var slots = fillSlots(kept, endReminders(rows, kept, s, latestTooSoon));
  kept.slice(slots.starts.length).forEach(function (g) { g.row.reason = SKIP_REASON.FULL; });

  var alarms = slots.starts.map(function (g) {
    var title = groupTitle(g);
    g.row.alarmTime = g.alarmTime;
    g.row.alarmTitle = title;
    g.row.late = g.late;
    return { alarmTime: g.alarmTime, meetingStart: g.start, title: title };
  }).concat(slots.ends.map(function (g) {
    g.row.endReminderTime = g.alarmTime;
    return { alarmTime: g.alarmTime, meetingEnd: g.end, title: groupTitle(g) };
  })).sort(function (a, b) { return a.alarmTime - b.alarmTime; });

  var refreshTime = nextSyncTime(current, s, utcOffsetS);
  if (alarms.length === MAX_ALARMS) {
    refreshTime = Math.min(refreshTime, alarms[MAX_ALARMS - 1].alarmTime + WAKEUP_WINDOW_S);
  }
  var busy = [];
  alarms.forEach(function (alarm) {
    busy.push(alarm.alarmTime);
    if (alarm.meetingStart !== undefined) busy.push(alarm.meetingStart);
  });
  // Sorted, so one forward pass settles every conflict.
  busy.sort(function (a, b) { return a - b; }).forEach(function (t) {
    if (Math.abs(refreshTime - t) < WAKEUP_WINDOW_S) refreshTime = t + WAKEUP_WINDOW_S;
  });

  return {
    rows: rows.map(function (row) {
      return {
        title: row.title,
        start: row.start,
        allDay: row.allDay,
        calendar: row.calendar,
        reason: row.reason,
        alarmTime: row.alarmTime,
        alarmTitle: row.alarmTitle || null,
        late: row.late,
        endReminderTime: row.endReminderTime || null
      };
    }),
    alarms: alarms,
    refreshTime: refreshTime
  };
}

/**
 * Builds the alarm plan the phone sends to the watch (rules: dryRun).
 *
 * @param {Array<{title: string, start: number, end: number, allDay: boolean,
 *   calendar: string}>} events - Calendar events; start and end are in unix seconds.
 * @param {number} now - Current time in unix seconds.
 * @param {Object} [settings] - Saved settings; missing keys use the defaults.
 * @param {number} [utcOffsetS] - Local time minus UTC, in seconds. Default 0.
 * @returns {{alarms: Array<{alarmTime: number, meetingStart: (number|undefined),
 *   meetingEnd: (number|undefined), title: string}>, refreshTime: number}} The
 *   plan; all times are integer unix seconds.
 */
function buildPlan(events, now, settings, utcOffsetS) {
  var result = dryRun(events, now, settings, utcOffsetS);
  return { alarms: result.alarms, refreshTime: result.refreshTime };
}

/**
 * Encodes a plan as the AppMessage dictionaries the phone sends, in order:
 * one message per alarm, then one SYNC_DONE message (see docs/protocol.md).
 *
 * @param {{alarms: Array<{alarmTime: number, meetingStart: (number|undefined),
 *   meetingEnd: (number|undefined), title: string}>, refreshTime: number}} plan -
 *   The result of buildPlan.
 * @returns {Array<Object>} AppMessage dictionaries keyed by message key name.
 */
function planMessages(plan) {
  var messages = plan.alarms.map(function (alarm, index) {
    var message = { ALARM_INDEX: index, ALARM_TIME: alarm.alarmTime, TITLE: alarm.title };
    if (alarm.meetingEnd === undefined) message.MEETING_START = alarm.meetingStart;
    else message.MEETING_END = alarm.meetingEnd;
    return message;
  });
  messages.push({
    SYNC_DONE: 1,
    ALARM_COUNT: plan.alarms.length,
    REFRESH_TIME: plan.refreshTime
  });
  return messages;
}

/**
 * Encodes the settings that the watch uses as one AppMessage dictionary.
 *
 * @param {Object} [settings] - Saved settings; missing keys use the defaults.
 * @returns {Object} The settings message keyed by message key name.
 */
function settingsMessage(settings) {
  var s = settingsWithDefaults(settings);
  return {
    ENABLED: s.enabled ? 1 : 0,
    PATTERN: s.pattern,
    RING_S: s.ringS,
    GAP_MS: s.gapMs,
    BACKLIGHT: s.backlight ? 1 : 0,
    SNOOZE: s.snooze ? 1 : 0
  };
}

/**
 * Builds every message of one sync reply: the settings message first, then,
 * while alarms are on, the SYNC_ERROR message or the plan messages.
 *
 * @param {Object} [settings] - Saved settings; missing keys use the defaults.
 * @param {(string|null)} errorText - The calendar read error, null on success.
 * @param {Array<Object>} events - Calendar events (ignored on error or when off).
 * @param {number} now - Current time in unix seconds.
 * @param {number} [utcOffsetS] - Local time minus UTC, in seconds. Default 0.
 * @returns {Array<Object>} AppMessage dictionaries in send order.
 */
function syncMessages(settings, errorText, events, now, utcOffsetS) {
  var s = settingsWithDefaults(settings);
  var messages = [settingsMessage(s)];
  if (!s.enabled) return messages;
  if (errorText) return messages.concat([{ SYNC_ERROR: errorText }]);
  return messages.concat(planMessages(buildPlan(events, now, s, utcOffsetS)));
}

module.exports = {
  DEFAULT_SETTINGS: DEFAULT_SETTINGS,
  END_REMINDER_OFF: END_REMINDER_OFF,
  MAX_ALARMS: MAX_ALARMS,
  SKIP_REASON: SKIP_REASON,
  settingsWithDefaults: settingsWithDefaults,
  syncsPerDay: syncsPerDay,
  nextSyncTime: nextSyncTime,
  calendarList: calendarList,
  dryRun: dryRun,
  buildPlan: buildPlan,
  planMessages: planMessages,
  settingsMessage: settingsMessage,
  syncMessages: syncMessages
};
