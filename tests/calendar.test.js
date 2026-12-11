'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { eventsFromEnvelope } = require('../src/pkjs/calendar.js');

// Same shapes the Pebble app's built-in Calendar plugin sends.
function instance(id, title, startsAt, allDay, calendar) {
  return {
    instanceId: id,
    properties: {
      name: { shortText: { text: title }, longText: { text: title } },
      starts_at: {
        shortText: { text: allDay ? 'All day' : '09:30' },
        longText: { text: allDay ? 'All day' : '09:30' },
        timestamp: { value: startsAt }
      },
      all_day: { boolean: { value: allDay } },
      calendar: { shortText: { text: calendar } }
    }
  };
}

test('reads title, start, all-day flag and calendar name from each plugin instance', () => {
  const envelope = {
    pluginUuid: 'plugin',
    validUntilMs: null,
    instances: [
      instance('0', 'Company holiday', 1767225600, true, 'Holidays'),
      instance('1', 'Standup', 1767232800, false, 'Work')
    ]
  };

  assert.deepEqual(eventsFromEnvelope(envelope), [
    { title: 'Company holiday', start: 1767225600, allDay: true, calendar: 'Holidays' },
    { title: 'Standup', start: 1767232800, allDay: false, calendar: 'Work' }
  ]);
});

test('returns no events for an empty calendar', () => {
  assert.deepEqual(eventsFromEnvelope({ pluginUuid: 'plugin', instances: [] }), []);
});
