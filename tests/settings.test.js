'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { parseSettingsResponse, settingsPageUrl, settingsWithPick } = require('../src/pkjs/settings.js');
const { buildSettingsModule, patternsFromC, readSources } = require('../scripts/build-settings-page.js');

const DATA_PREFIX = 'data:text/html;charset=utf-8,';
const RESULT = { enabled: true, mutedCalendars: ['Personal'], leadS: 300, pattern: 1, test: true };

/**
 * Builds the real page module from the repo sources and returns its string.
 */
function builtPage() {
  const module = { exports: null };
  new Function('module', buildSettingsModule(readSources()))(module);
  return module.exports;
}

/**
 * Returns the page input that a data URL carries.
 */
function inputOf(url) {
  assert.ok(url.startsWith(DATA_PREFIX));
  const html = decodeURIComponent(url.slice(DATA_PREFIX.length));
  const match = html.match(/var INPUT = (.*);\n/);
  assert.ok(match, 'the page has its input');
  return { html, input: JSON.parse(match[1]) };
}

test('reads the page result that the Pebble app passes decoded', () => {
  assert.deepEqual(parseSettingsResponse(JSON.stringify(RESULT)), {
    settings: { enabled: true, mutedCalendars: ['Personal'], leadS: 300, pattern: 1 },
    test: true
  });
});

test('reads the page result that the emulator passes URL-encoded', () => {
  const result = { mutedCalendars: ['50% team'], snooze: false, test: false };

  assert.deepEqual(parseSettingsResponse(encodeURIComponent(JSON.stringify(result))), {
    settings: { mutedCalendars: ['50% team'], snooze: false },
    test: false
  });
});

test('ignores a page that closed with no result', () => {
  assert.equal(parseSettingsResponse(''), null);
});

test('opens the built page with the planner, the patterns and the input', () => {
  const input = {
    settings: { leadS: 60 },
    events: [{ title: '</script><b>Standup', start: 1767236400, allDay: false, calendar: 'Work' }],
    error: null
  };

  const { html, input: carried } = inputOf(settingsPageUrl(builtPage(), input));

  assert.deepEqual(carried, input);
  assert.ok(!html.includes('</script><b>'), 'an event title cannot end the page script');
  assert.ok(html.includes('function buildPlan(events, now, settings, utcOffsetS)'));
  assert.ok(html.includes('"name":"Jackhammer"'));
  assert.ok(!html.includes('/*@'), 'every slot is filled');
});

test('saves a vibration picked on the watch over the saved settings', () => {
  const saved = { enabled: true, mutedCalendars: ['Home'], leadS: 300, pattern: 0, stale: 1 };

  assert.deepEqual(settingsWithPick(saved, 2), {
    enabled: true, mutedCalendars: ['Home'], leadS: 300, pattern: 2
  });
});

test('saves a vibration picked on the watch when no settings were saved', () => {
  assert.deepEqual(settingsWithPick(null, 4), { pattern: 4 });
});

test('accepts each pattern id of the watch and rejects any other pick', () => {
  const count = patternsFromC(readSources().patternC).length;

  for (let id = 0; id < count; id++) {
    assert.equal(settingsWithPick(null, id).pattern, id);
  }
  for (const bad of [-1, count, 1.5, '2', null, undefined]) {
    assert.equal(settingsWithPick({ pattern: 1 }, bad), null, `pick ${bad}`);
  }
});

test('reads every vibration pattern of the watch, in id order', () => {
  const patterns = patternsFromC(readSources().patternC);

  assert.deepEqual(patterns.map((p) => [p.name, p.segments.length]), [
    ['Reveille', 123],
    ['Pulse', 7],
    ['Jackhammer', 23],
    ['Heartbeat', 7],
    ['Nudge', 3]
  ]);
});
