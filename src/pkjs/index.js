'use strict';

/*
 * Phone side of Meeting Alarm. On REQUEST_SYNC from the watch it reads the
 * upcoming events from the Pebble app's built-in Calendar plugin, builds the
 * alarm plan with the saved settings and sends both to the watch. It also
 * opens the settings page and saves its result, and saves the vibration
 * picked on the watch (PATTERN_PICK). Protocol: docs/protocol.md.
 */

var plan = require('./plan');
var calendar = require('./calendar');
var settingsPage = require('./settings');
// Built by scripts/build-settings-page.js during `pebble build`.
var SETTINGS_PAGE = require('./settings_page');

// The plugin returns events soonest first, in-progress and all-day ones
// included; 50 covers two busy days.
var EVENT_LIMIT = 50;
// The first read can wait on the user's answer to the Calendar permission prompt.
var CALENDAR_TIMEOUT_MS = 20000;
// AppMessage can NACK when the watch is busy; each message gets this many tries.
var SEND_ATTEMPTS = 3;
// SYNC_ERROR texts stay short so the watch can show them on one line.
var ERROR_TEXT = {
  PERMISSION_DENIED: 'Calendar access denied',
  PLUGIN_UNAVAILABLE: 'Calendar plugin off',
  TIMEOUT: 'Calendar timeout'
};
var ERROR_TEXT_MAX = 32;
// localStorage key of the settings the settings page saved.
var SETTINGS_KEY = 'settings';

var syncing = false;
// A sync asked for while one runs: { test: boolean }, run when it ends.
var queued = null;

/**
 * Reads the settings as saved: null when none were saved.
 */
function storedSettings() {
  return JSON.parse(localStorage.getItem(SETTINGS_KEY));
}

/**
 * Saves the settings: a settings page result, or a pattern picked on the watch.
 */
function saveSettings(settings) {
  localStorage.setItem(SETTINGS_KEY, JSON.stringify(settings));
}

/**
 * Reads the saved settings; missing keys use the defaults.
 */
function savedSettings() {
  return plan.settingsWithDefaults(storedSettings());
}

/**
 * Returns local time minus UTC for the given time, in seconds.
 */
function utcOffsetS(nowS) {
  return -new Date(nowS * 1000).getTimezoneOffset() * 60;
}

/**
 * Sends the messages one after another; each waits for the previous ACK.
 * Calls done(true) when all are delivered, done(false) on a final NACK.
 */
function sendInOrder(messages, done) {
  var index = 0;
  var attempts = 0;
  function sendNext() {
    if (index === messages.length) {
      done(true);
      return;
    }
    Pebble.sendAppMessage(messages[index], function () {
      index += 1;
      attempts = 0;
      sendNext();
    }, function () {
      attempts += 1;
      if (attempts < SEND_ATTEMPTS) sendNext();
      else done(false);
    });
  }
  sendNext();
}

/**
 * Reads the current upcoming events once from the Calendar plugin.
 * Calls callback(errorText, events): errorText is null on success.
 */
function readCalendar(callback) {
  // Pebble apps without the plugin API (older phone apps) have no subscribeToSource.
  if (typeof Pebble.subscribeToSource !== 'function') {
    callback(ERROR_TEXT.PLUGIN_UNAVAILABLE, null);
    return;
  }
  var finished = false;
  var subscription = null;
  var timer = setTimeout(function () {
    finish(ERROR_TEXT.TIMEOUT, null);
  }, CALENDAR_TIMEOUT_MS);

  function finish(errorText, events) {
    if (finished) return;
    finished = true;
    clearTimeout(timer);
    subscription.unsubscribe();
    callback(errorText, events);
  }

  subscription = Pebble.subscribeToSource({
    category: 'calendar',
    item: 'event',
    properties: ['name', 'starts_at', 'ends_at', 'all_day', 'calendar'],
    limit: EVENT_LIMIT,
    onData: function (envelope) {
      finish(null, calendar.eventsFromEnvelope(envelope));
    },
    onError: function (error) {
      console.log('Meeting Alarm: calendar error ' + error.code + ': ' + error.message);
      finish(ERROR_TEXT[error.code] || ('Calendar ' + error.code).slice(0, ERROR_TEXT_MAX), null);
    }
  });
}

/**
 * Sends one sync reply to the watch: the settings, then the plan (or the
 * calendar error) while alarms are on, then TEST_ALARM when asked.
 */
function sendSync(settings, errorText, events, test) {
  var now = Math.floor(Date.now() / 1000);
  var messages = plan.syncMessages(settings, errorText, events, now, utcOffsetS(now));
  var done = messages[messages.length - 1];
  if (!settings.enabled) {
    console.log('Meeting Alarm: alarms off');
  } else if (done.SYNC_DONE) {
    console.log('Meeting Alarm: ' + events.length + ' events, ' + done.ALARM_COUNT +
      ' alarms, refresh at ' + done.REFRESH_TIME);
  }
  if (test) messages.push({ TEST_ALARM: 1 });
  sendInOrder(messages, function (ok) {
    syncing = false;
    if (!ok) console.log('Meeting Alarm: watch did not accept the plan');
    if (queued) {
      var next = queued;
      queued = null;
      sync(next.test);
    }
  });
}

/**
 * Runs one sync: read the calendar (only while alarms are on), build the
 * plan with the saved settings, send it to the watch. A REQUEST_SYNC that
 * arrives while a sync runs is a repeat of the watch's request: dropped.
 *
 * @param {boolean} test - Also ask the watch for a test alarm.
 */
function sync(test) {
  if (syncing) return;
  syncing = true;
  var settings = savedSettings();
  if (!settings.enabled) {
    sendSync(settings, null, null, test);
    return;
  }
  readCalendar(function (errorText, events) {
    sendSync(settings, errorText, events, test);
  });
}

Pebble.addEventListener('ready', function () {
  console.log('Meeting Alarm: phone side ready');
});

/**
 * Saves the vibration the user picked on the watch. The watch already uses
 * it (it stores the pick on this message's ACK), so no sync follows unless a
 * sync runs now: that sync read the old settings and would send the old
 * pattern back, so a second sync is queued to send the pick again.
 */
function pickPattern(pattern) {
  var settings = settingsPage.settingsWithPick(storedSettings(), pattern);
  if (!settings) {
    console.log('Meeting Alarm: pattern pick ' + pattern + ' rejected');
    return;
  }
  saveSettings(settings);
  if (syncing) queued = { test: !!(queued && queued.test) };
  console.log('Meeting Alarm: pattern picked ' + pattern);
}

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload.REQUEST_SYNC !== undefined) sync(false);
  if (e.payload.PATTERN_PICK !== undefined) pickPattern(e.payload.PATTERN_PICK);
});

Pebble.addEventListener('showConfiguration', function () {
  readCalendar(function (errorText, events) {
    Pebble.openURL(settingsPage.settingsPageUrl(SETTINGS_PAGE, {
      settings: savedSettings(),
      events: events || [],
      error: errorText
    }));
  });
});

Pebble.addEventListener('webviewclosed', function (e) {
  var result = settingsPage.parseSettingsResponse(e.response);
  if (!result) return;
  saveSettings(result.settings);
  console.log('Meeting Alarm: settings saved' + (result.test ? ', test alarm asked' : ''));
  // A save is never dropped: while a sync runs, another sync follows it.
  if (syncing) queued = { test: result.test || !!(queued && queued.test) };
  else sync(result.test);
});
