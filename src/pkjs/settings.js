'use strict';

/*
 * Pure helpers for the settings page round trip: build the page URL with its
 * input, and read the page's result. No Pebble globals. ES5 syntax to match
 * the PebbleKit JS runtime.
 */

var plan = require('./plan');

// Placeholder in the page template that receives the page input as JSON.
var INPUT_SLOT = '/*@input@*/null';

/**
 * Builds the data URL that opens the settings page with its input.
 *
 * @param {string} template - The built page (src/pkjs/settings_page.js).
 * @param {{settings: Object, events: Array<Object>, error: (string|null)}} input -
 *   Saved settings, the calendar events of the next 7 days, and the calendar
 *   read error (null on success).
 * @returns {string} A `data:text/html` URL for Pebble.openURL.
 */
function settingsPageUrl(template, input) {
  // "<" as <: an event title such as "</script>" cannot end the script.
  var json = JSON.stringify(input).replace(/</g, '\\u003c');
  var at = template.indexOf(INPUT_SLOT);
  var html = template.slice(0, at) + json + template.slice(at + INPUT_SLOT.length);
  return 'data:text/html;charset=utf-8,' + encodeURIComponent(html);
}

/**
 * Reads the settings page result from the webviewclosed event.
 *
 * The Pebble app passes the JSON after `pebblejs://close#` already decoded;
 * the emulator's phone passes it URL-encoded, so a response that is not JSON
 * is decoded first.
 *
 * @param {string} response - `e.response` of the webviewclosed event.
 * @returns {({settings: Object, test: boolean}|null)} The settings keys the
 *   page returned (only keys of DEFAULT_SETTINGS) and whether the user asked
 *   for a test alarm; null when the page closed with no result.
 */
function parseSettingsResponse(response) {
  if (!response) return null;
  var data;
  try {
    data = JSON.parse(response);
  } catch (notJson) {
    data = JSON.parse(decodeURIComponent(response));
  }
  var settings = {};
  Object.keys(plan.DEFAULT_SETTINGS).forEach(function (key) {
    if (data[key] !== undefined) settings[key] = data[key];
  });
  return { settings: settings, test: data.test === true };
}

module.exports = {
  settingsPageUrl: settingsPageUrl,
  parseSettingsResponse: parseSettingsResponse
};
