'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { buildPlan, planMessages } = require('../src/pkjs/plan.js');

// 2026-01-01T00:00:00Z, on a minute boundary.
const NOW = 1767225600;

function meeting(title, start) {
  return { title, start, allDay: false };
}

test('drops all-day events', () => {
  const plan = buildPlan([
    { title: 'Holiday', start: 1767229200, allDay: true },
    meeting('Standup', 1767232800)
  ], NOW);

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767232740, meetingStart: 1767232800, title: 'Standup' }
  ]);
});

test('drops events that start 90 s or less from now', () => {
  const plan = buildPlan([
    meeting('Too soon', 1767225690),
    meeting('Just in time', 1767225691)
  ], NOW);

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767225631, meetingStart: 1767225691, title: 'Just in time' }
  ]);
});

test('merges meetings that start in the same minute into one alarm', () => {
  const plan = buildPlan([
    meeting('Design review', 1767229200),
    meeting('Lunch', 1767229230),
    meeting('Sync', 1767229200)
  ], NOW);

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767229140, meetingStart: 1767229200, title: 'Design review +2' }
  ]);
});

test('drops an alarm less than 60 s after the previous kept alarm', () => {
  const plan = buildPlan([
    meeting('A', 1767229230),
    meeting('B', 1767229270),
    meeting('C', 1767229330),
    meeting('D', 1767229390)
  ], NOW);

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767229170, meetingStart: 1767229230, title: 'A' },
    { alarmTime: 1767229270, meetingStart: 1767229330, title: 'C' },
    { alarmTime: 1767229330, meetingStart: 1767229390, title: 'D' }
  ]);
});

test('keeps 7 alarms and refreshes 60 s after the last one', () => {
  const events = [];
  for (let i = 1; i <= 8; i += 1) events.push(meeting('M' + i, NOW + i * 600));

  const plan = buildPlan(events, NOW);

  assert.deepEqual(plan.alarms.map((a) => [a.title, a.alarmTime]), [
    ['M1', 1767226140],
    ['M2', 1767226740],
    ['M3', 1767227340],
    ['M4', 1767227940],
    ['M5', 1767228540],
    ['M6', 1767229140],
    ['M7', 1767229740]
  ]);
  assert.equal(plan.refreshTime, 1767229800);
});

test('refreshes 3 h from now when fewer than 7 alarms are kept', () => {
  const plan = buildPlan([meeting('Standup', 1767232800)], NOW);

  assert.equal(plan.refreshTime, 1767236400);
});

test('moves the refresh forward out of every alarm window', () => {
  const plan = buildPlan([
    meeting('Late call', 1767236430),
    meeting('Later call', 1767236490)
  ], NOW);

  assert.deepEqual(plan.alarms.map((a) => a.alarmTime), [1767236370, 1767236430]);
  assert.equal(plan.refreshTime, 1767236490);
});

test('cuts a long title to 48 bytes without splitting a character', () => {
  const plan = buildPlan([
    meeting('a' + 'é'.repeat(30), 1767232800),
    meeting('x'.repeat(46) + '🚀', 1767236400)
  ], NOW);

  assert.deepEqual(plan.alarms.map((a) => a.title), [
    'a' + 'é'.repeat(23),
    'x'.repeat(46)
  ]);
});

test('keeps the " +N" suffix when it cuts a merged title', () => {
  const plan = buildPlan([
    meeting('é'.repeat(30), 1767232800),
    meeting('Other', 1767232800)
  ], NOW);

  assert.equal(plan.alarms[0].title, 'é'.repeat(22) + ' +1');
  assert.equal(Buffer.byteLength(plan.alarms[0].title, 'utf8'), 47);
});

test('labels an untitled meeting', () => {
  const plan = buildPlan([meeting('  ', 1767232800)], NOW);

  assert.equal(plan.alarms[0].title, 'Meeting');
});

test('encodes the plan as alarm messages then one SYNC_DONE message', () => {
  const messages = planMessages(buildPlan([
    meeting('Standup', 1767232800),
    meeting('Retro', 1767234600)
  ], NOW));

  assert.deepEqual(messages, [
    { ALARM_INDEX: 0, ALARM_TIME: 1767232740, MEETING_START: 1767232800, TITLE: 'Standup' },
    { ALARM_INDEX: 1, ALARM_TIME: 1767234540, MEETING_START: 1767234600, TITLE: 'Retro' },
    { SYNC_DONE: 1, ALARM_COUNT: 2, REFRESH_TIME: 1767236400 }
  ]);
});

test('encodes an empty plan as a single SYNC_DONE message', () => {
  assert.deepEqual(planMessages(buildPlan([], NOW)), [
    { SYNC_DONE: 1, ALARM_COUNT: 0, REFRESH_TIME: 1767236400 }
  ]);
});
