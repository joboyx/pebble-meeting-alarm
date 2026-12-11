'use strict';

/*
 * Phone side of Meeting Alarm. On REQUEST_SYNC from the watch it reads the
 * upcoming events from the Pebble app's built-in Calendar plugin, builds the
 * alarm plan and sends it to the watch. Protocol: docs/protocol.md.
 */

var plan = require('./plan');
var calendar = require('./calendar');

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

var syncing = false;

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
    properties: ['name', 'starts_at', 'all_day'],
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
 * Runs one sync: read the calendar, build the plan, send it to the watch.
 */
function sync() {
  if (syncing) return;
  syncing = true;
  readCalendar(function (errorText, events) {
    var messages;
    if (errorText) {
      messages = [{ SYNC_ERROR: errorText }];
    } else {
      var result = plan.buildPlan(events, Math.floor(Date.now() / 1000));
      console.log('Meeting Alarm: ' + events.length + ' events, ' + result.alarms.length +
        ' alarms, refresh at ' + result.refreshTime);
      messages = plan.planMessages(result);
    }
    sendInOrder(messages, function (ok) {
      syncing = false;
      if (!ok) console.log('Meeting Alarm: watch did not accept the plan');
    });
  });
}

Pebble.addEventListener('ready', function () {
  console.log('Meeting Alarm: phone side ready');
});

Pebble.addEventListener('appmessage', function (e) {
  if (e.payload.REQUEST_SYNC !== undefined) sync();
});
