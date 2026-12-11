'use strict';

/*
 * Pure alarm planner. It turns calendar events into the wakeup plan that the
 * watch stores and schedules. No Pebble globals: Node tests load it directly.
 * ES5 syntax on purpose, to match what the PebbleKit JS runtime accepts.
 */

// The alarm fires this many seconds before the meeting starts.
var ALARM_LEAD_S = 60;
// Wakeup API: no wakeup within 30 s of the current time.
var WAKEUP_MIN_DELAY_S = 30;
// Wakeup API: each wakeup blocks a one-minute window on either side.
var WAKEUP_WINDOW_S = 60;
// Wakeup API allows 8 wakeups per app; slot 8 is kept for the refresh wakeup.
var MAX_ALARMS = 7;
// The watch asks for a new plan at least this often.
var REFRESH_INTERVAL_S = 3 * 60 * 60;
// The watch stores titles in a 49-byte buffer (48 bytes plus the terminator).
var TITLE_MAX_BYTES = 48;
// A calendar event can have an empty title; the alarm still needs a label.
var UNTITLED = 'Meeting';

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
 * Builds the alarm plan the phone sends to the watch.
 *
 * Rules:
 * - All-day events are dropped.
 * - Events that start at or before now + 90 s are dropped: their wakeup
 *   (start - 60 s) would fall within 30 s of now.
 * - Events that start in the same minute become one alarm titled
 *   "<first title> +N".
 * - Alarms are sorted by time; an alarm less than 60 s after the previous
 *   kept alarm is dropped (the earlier one stays).
 * - At most 7 alarms are kept; wakeup slot 8 is for the refresh.
 * - refreshTime is now + 3 h, or the last alarm + 60 s when 7 alarms were
 *   kept and that is sooner; it moves forward out of any alarm's 60 s window.
 *
 * @param {Array<{title: string, start: number, allDay: boolean}>} events -
 *   Calendar events; start is in unix seconds.
 * @param {number} now - Current time in unix seconds.
 * @returns {{alarms: Array<{alarmTime: number, meetingStart: number, title: string}>,
 *   refreshTime: number}} The plan; all times are integer unix seconds.
 */
function buildPlan(events, now) {
  var current = Math.floor(now);
  var latestTooSoon = current + WAKEUP_MIN_DELAY_S + ALARM_LEAD_S;

  var timed = events
    .map(function (event, order) {
      return {
        title: String(event.title || ''),
        start: Math.floor(Number(event.start)),
        allDay: !!event.allDay,
        order: order
      };
    })
    .filter(function (event) {
      return !event.allDay && event.start > latestTooSoon;
    })
    .sort(function (a, b) {
      return a.start - b.start || a.order - b.order;
    });

  var groups = [];
  timed.forEach(function (event) {
    var last = groups[groups.length - 1];
    if (last && Math.floor(last.start / 60) === Math.floor(event.start / 60)) {
      last.extra += 1;
      return;
    }
    groups.push({ start: event.start, title: event.title, extra: 0 });
  });

  var alarms = [];
  groups.forEach(function (group) {
    if (alarms.length === MAX_ALARMS) return;
    var alarmTime = group.start - ALARM_LEAD_S;
    var previous = alarms[alarms.length - 1];
    if (previous && alarmTime - previous.alarmTime < WAKEUP_WINDOW_S) return;
    alarms.push({ alarmTime: alarmTime, meetingStart: group.start, title: groupTitle(group) });
  });

  var refreshTime = current + REFRESH_INTERVAL_S;
  if (alarms.length === MAX_ALARMS) {
    refreshTime = Math.min(refreshTime, alarms[MAX_ALARMS - 1].alarmTime + WAKEUP_WINDOW_S);
  }
  // Alarms are sorted, so one forward pass settles every conflict.
  alarms.forEach(function (alarm) {
    if (Math.abs(refreshTime - alarm.alarmTime) < WAKEUP_WINDOW_S) {
      refreshTime = alarm.alarmTime + WAKEUP_WINDOW_S;
    }
  });

  return { alarms: alarms, refreshTime: refreshTime };
}

/**
 * Encodes a plan as the AppMessage dictionaries the phone sends, in order:
 * one message per alarm, then one SYNC_DONE message (see docs/protocol.md).
 *
 * @param {{alarms: Array<{alarmTime: number, meetingStart: number, title: string}>,
 *   refreshTime: number}} plan - The result of buildPlan.
 * @returns {Array<Object>} AppMessage dictionaries keyed by message key name.
 */
function planMessages(plan) {
  var messages = plan.alarms.map(function (alarm, index) {
    return {
      ALARM_INDEX: index,
      ALARM_TIME: alarm.alarmTime,
      MEETING_START: alarm.meetingStart,
      TITLE: alarm.title
    };
  });
  messages.push({
    SYNC_DONE: 1,
    ALARM_COUNT: plan.alarms.length,
    REFRESH_TIME: plan.refreshTime
  });
  return messages;
}

module.exports = {
  buildPlan: buildPlan,
  planMessages: planMessages
};
