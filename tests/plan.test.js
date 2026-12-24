'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const {
  buildPlan, dryRun, planMessages, nextSyncTime, syncsPerDay, calendarList,
  settingsWithDefaults, settingsMessage, syncMessages
} = require('../src/pkjs/plan.js');

// 2026-01-01T00:00:00Z, on a minute boundary. With the default settings and
// UTC, the next sync slot is 02:00 (outside active hours: 17, 20, 23, 2, 5).
const NOW = 1767225600;
const NEXT_SLOT = 1767232800;
const UTC_PLUS_8 = 8 * 3600;

function meeting(title, start, calendar) {
  return { title, start, allDay: false, calendar: calendar || 'Work' };
}

test('drops all-day events', () => {
  const plan = buildPlan([
    { title: 'Holiday', start: 1767229200, allDay: true, calendar: 'Holidays' },
    meeting('Standup', 1767236400)
  ], NOW);

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767236340, meetingStart: 1767236400, title: 'Standup' }
  ]);
});

test('rings all-day events when skipAllDay is off', () => {
  const plan = buildPlan([
    { title: 'Holiday', start: 1767229200, allDay: true, calendar: 'Holidays' }
  ], NOW, { skipAllDay: false });

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767229140, meetingStart: 1767229200, title: 'Holiday' }
  ]);
});

test('drops the events of a muted calendar', () => {
  const plan = buildPlan([
    meeting('Standup', 1767236400, 'Work'),
    meeting('Gym', 1767238200, 'Personal')
  ], NOW, { mutedCalendars: ['Personal'] });

  assert.deepEqual(plan.alarms.map((a) => a.title), ['Standup']);
});

test('drops events that start 30 s or less from now', () => {
  const plan = buildPlan([
    meeting('Too soon', 1767225630),
    meeting('Standup', 1767236400)
  ], NOW);

  assert.deepEqual(plan.alarms.map((a) => a.title), ['Standup']);
});

test('rings the lead time before the start', () => {
  const plan = buildPlan([meeting('Retro', 1767236400)], NOW, { leadS: 300 });

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767236100, meetingStart: 1767236400, title: 'Retro' }
  ]);
});

test('rings at the start when the lead time is 30 s away or already passed', () => {
  // Lead 10 min. Design review starts in 9 min: its lead time passed 1 min ago.
  const passed = dryRun([meeting('Design review', 1767226140)], NOW, { leadS: 600 });
  assert.deepEqual(passed.alarms, [
    { alarmTime: 1767226140, meetingStart: 1767226140, title: 'Design review' }
  ]);
  assert.equal(passed.rows[0].late, true);

  // Lead 1 min, starts in 90 s: the lead time is 30 s away, too close for a wakeup.
  const tooClose = dryRun([meeting('Standup', 1767225690)], NOW);
  assert.deepEqual(tooClose.alarms.map((a) => a.alarmTime), [1767225690]);

  // One second later start: on time.
  const onTime = dryRun([meeting('Standup', 1767225691)], NOW);
  assert.deepEqual(onTime.alarms.map((a) => a.alarmTime), [1767225631]);
  assert.equal(onTime.rows[0].late, false);
});

test('a late alarm never takes the place of an alarm on time', () => {
  // Lead 10 min. Standup starts in 5 min (late, rings at its start), the time
  // at which Retro, 10 min later, rings on time.
  const result = dryRun([
    meeting('Standup', 1767225900),
    meeting('Retro', 1767226500)
  ], NOW, { leadS: 600 });

  assert.deepEqual(result.alarms, [
    { alarmTime: 1767225900, meetingStart: 1767226500, title: 'Retro' }
  ]);
  assert.deepEqual(result.rows.map((r) => r.reason), ['tooClose', null]);
});

test('sends late and on-time alarms in alarm-time order', () => {
  // Lead 10 min. Standup and Sync are late (starts +2 min, +8 min); Retro
  // starts at +15 min and rings on time at +5 min, between them.
  const plan = buildPlan([
    meeting('Standup', 1767225720),
    meeting('Sync', 1767226080),
    meeting('Retro', 1767226500)
  ], NOW, { leadS: 600 });

  assert.deepEqual(plan.alarms.map((a) => [a.title, a.alarmTime]), [
    ['Standup', 1767225720],
    ['Retro', 1767225900],
    ['Sync', 1767226080]
  ]);
});

test('rings at the start with a 0 min lead', () => {
  const plan = buildPlan([meeting('Standup', 1767236400)], NOW, { leadS: 0 });

  assert.deepEqual(plan.alarms, [
    { alarmTime: 1767236400, meetingStart: 1767236400, title: 'Standup' }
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

test('keeps 6 alarms and refreshes after the 6th meeting start', () => {
  const events = [];
  for (let i = 1; i <= 8; i += 1) events.push(meeting('M' + i, NOW + i * 600));

  const result = dryRun(events, NOW);

  assert.deepEqual(result.alarms.map((a) => [a.title, a.alarmTime]), [
    ['M1', 1767226140],
    ['M2', 1767226740],
    ['M3', 1767227340],
    ['M4', 1767227940],
    ['M5', 1767228540],
    ['M6', 1767229140]
  ]);
  assert.deepEqual(result.rows.map((r) => r.reason), [null, null, null, null, null, null, 'full', 'full']);
  // The 6th alarm + 60 s is M6's start, so the refresh moves 60 s past it.
  assert.equal(result.refreshTime, 1767229260);
});

test('refreshes at the next sync slot when fewer than 6 alarms are kept', () => {
  const plan = buildPlan([meeting('Standup', 1767236400)], NOW);

  assert.equal(plan.refreshTime, NEXT_SLOT);
});

test('moves the refresh forward out of every alarm time and meeting start', () => {
  const plan = buildPlan([
    meeting('Late call', 1767232830),
    meeting('Later call', 1767232920)
  ], NOW);

  assert.deepEqual(plan.alarms.map((a) => a.alarmTime), [1767232770, 1767232860]);
  assert.equal(plan.refreshTime, 1767232980);
});

test('tells why each event gets no alarm', () => {
  const result = dryRun([
    meeting('Retro', 1767236400),
    meeting('Gym', 1767232800, 'Personal'),
    { title: 'Holiday', start: 1767225600, allDay: true, calendar: 'Holidays' },
    meeting('Too soon', 1767225630),
    meeting('Design review', 1767240030),
    meeting('Lunch', 1767240050),
    meeting('Planning', 1767240070)
  ], NOW, { mutedCalendars: ['Personal'] });

  assert.deepEqual(result.rows.map((r) => [r.title, r.reason, r.alarmTitle]), [
    ['Holiday', 'allDay', null],
    ['Too soon', 'tooSoon', null],
    ['Gym', 'muted', null],
    ['Retro', null, 'Retro'],
    ['Design review', null, 'Design review +1'],
    ['Lunch', 'sameMinute', null],
    ['Planning', 'tooClose', null]
  ]);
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

test('next sync: on the hour in active hours, from the end of active hours outside', () => {
  // [local time, UTC unix now, expected UTC unix], default 8:00 AM to 5:00 PM in UTC+8.
  const cases = [
    ['20:40', 1767271200, 1767279600], // → 23:00
    ['09:10', 1767229800, 1767232800], // → 10:00
    ['07:10', 1767222600, 1767225600], // → 08:00, the start of active hours
    ['16:30', 1767256200, 1767258000] // → 17:00, the end of active hours
  ];
  assert.equal(cases.length, 4);
  for (const [local, now, expected] of cases) {
    assert.equal(nextSyncTime(now, {}, UTC_PLUS_8), expected, local);
  }
});

test('next sync: every 30 min falls on :00 and :30', () => {
  assert.equal(nextSyncTime(1767229800, { activeEveryS: 1800 }, UTC_PLUS_8), 1767231000);
});

test('next sync: a slot within 30 s of now is skipped', () => {
  // 09:59:40 UTC: 10:00 is 20 s away, so the next slot is 11:00.
  assert.equal(nextSyncTime(1767261580, {}, 0), 1767265200);
});

test('next sync: active hours that cross midnight (3:00 PM to 12:00 AM)', () => {
  const settings = { activeStart: '15:00', activeEnd: '00:00' };
  // [local time, now, expected], UTC.
  const cases = [
    ['23:40', 1767310800, 1767312000], // → 00:00, the end of active hours
    ['00:10', 1767226200, 1767236400], // → 03:00, outside
    ['14:20', 1767277200, 1767279600], // → 15:00, after the 12:00 outside slot
    ['16:05', 1767283500, 1767286800] // → 17:00, inside
  ];
  assert.equal(cases.length, 4);
  for (const [local, now, expected] of cases) {
    assert.equal(nextSyncTime(now, settings, 0), expected, local);
  }
});

test('counts the syncs of a day', () => {
  assert.deepEqual(syncsPerDay({}), { active: 9, outside: 5 });
  assert.deepEqual(syncsPerDay({ activeStart: '15:00', activeEnd: '00:00', activeEveryS: 1800 }),
    { active: 18, outside: 5 });
});

test('lists calendars seen in the events, then muted calendars not seen', () => {
  const list = calendarList([
    meeting('Standup', 1767236400, 'Work'),
    meeting('Gym', 1767238200, 'Personal'),
    meeting('Retro', 1767240000, 'Work')
  ], ['Personal', 'Old team']);

  assert.deepEqual(list, [
    { name: 'Work', count: 2, muted: false },
    { name: 'Personal', count: 1, muted: true },
    { name: 'Old team', count: 0, muted: true }
  ]);
});

test('fills missing settings with the defaults', () => {
  const settings = settingsWithDefaults({ leadS: 300, snooze: false });

  assert.equal(settings.leadS, 300);
  assert.equal(settings.snooze, false);
  assert.equal(settings.enabled, true);
  assert.deepEqual(settings.mutedCalendars, []);
  assert.equal(settings.activeStart, '08:00');
  assert.equal(settings.activeEnd, '17:00');
});

test('encodes the plan as alarm messages then one SYNC_DONE message', () => {
  const messages = planMessages(buildPlan([
    meeting('Standup', 1767236400),
    meeting('Retro', 1767238200)
  ], NOW));

  assert.deepEqual(messages, [
    { ALARM_INDEX: 0, ALARM_TIME: 1767236340, MEETING_START: 1767236400, TITLE: 'Standup' },
    { ALARM_INDEX: 1, ALARM_TIME: 1767238140, MEETING_START: 1767238200, TITLE: 'Retro' },
    { SYNC_DONE: 1, ALARM_COUNT: 2, REFRESH_TIME: NEXT_SLOT }
  ]);
});

test('encodes an empty plan as a single SYNC_DONE message', () => {
  assert.deepEqual(planMessages(buildPlan([], NOW)), [
    { SYNC_DONE: 1, ALARM_COUNT: 0, REFRESH_TIME: NEXT_SLOT }
  ]);
});

test('encodes the watch settings as one message', () => {
  assert.deepEqual(settingsMessage({}), {
    ENABLED: 1, PATTERN: 0, RING_S: 120, GAP_MS: 2000, BACKLIGHT: 1, SNOOZE: 1
  });
  assert.deepEqual(settingsMessage({
    enabled: false, pattern: 1, ringS: 60, gapMs: 5000, backlight: false, snooze: false
  }), { ENABLED: 0, PATTERN: 1, RING_S: 60, GAP_MS: 5000, BACKLIGHT: 0, SNOOZE: 0 });
});

test('a sync reply starts with the settings, then the plan', () => {
  assert.deepEqual(syncMessages({ pattern: 2 }, null, [meeting('Standup', 1767236400)], NOW, 0), [
    { ENABLED: 1, PATTERN: 2, RING_S: 120, GAP_MS: 2000, BACKLIGHT: 1, SNOOZE: 1 },
    { ALARM_INDEX: 0, ALARM_TIME: 1767236340, MEETING_START: 1767236400, TITLE: 'Standup' },
    { SYNC_DONE: 1, ALARM_COUNT: 1, REFRESH_TIME: NEXT_SLOT }
  ]);
});

test('a sync reply carries the calendar error after the settings', () => {
  assert.deepEqual(syncMessages({}, 'Calendar timeout', null, NOW, 0), [
    { ENABLED: 1, PATTERN: 0, RING_S: 120, GAP_MS: 2000, BACKLIGHT: 1, SNOOZE: 1 },
    { SYNC_ERROR: 'Calendar timeout' }
  ]);
});

test('with alarms off, a sync reply is the settings message only', () => {
  assert.deepEqual(syncMessages({ enabled: false }, null, [meeting('Standup', 1767236400)], NOW, 0), [
    { ENABLED: 0, PATTERN: 0, RING_S: 120, GAP_MS: 2000, BACKLIGHT: 1, SNOOZE: 1 }
  ]);
});

// The end reminder. 1767236400 is 03:00, so a one-hour meeting ends at 1767240000.
function block(title, start, end) {
  return { title, start, end, allDay: false, calendar: 'Work' };
}

function reminders(events, settings, now) {
  return buildPlan(events, now || NOW, settings).alarms
    .filter((a) => a.meetingEnd !== undefined)
    .map((a) => [a.title, a.alarmTime, a.meetingEnd]);
}

test('plans no end reminder by default', () => {
  assert.deepEqual(buildPlan([block('Budget review', 1767236400, 1767240000)], NOW).alarms, [
    { alarmTime: 1767236340, meetingStart: 1767236400, title: 'Budget review' }
  ]);
});

test('reminds at the end, or 5 min before it', () => {
  const events = [block('Budget review', 1767236400, 1767240000)];

  assert.deepEqual(buildPlan(events, NOW, { endLeadS: 0 }).alarms, [
    { alarmTime: 1767236340, meetingStart: 1767236400, title: 'Budget review' },
    { alarmTime: 1767240000, meetingEnd: 1767240000, title: 'Budget review' }
  ]);
  assert.deepEqual(reminders(events, { endLeadS: 300 }), [['Budget review', 1767239700, 1767240000]]);
});

test('reminds at the end of a meeting that already started, until 30 s before', () => {
  const events = [block('Budget review', 1767236400, 1767240000)];

  assert.deepEqual(reminders(events, { endLeadS: 0 }, 1767238000), [
    ['Budget review', 1767240000, 1767240000]
  ]);
  assert.deepEqual(reminders(events, { endLeadS: 0 }, 1767239970), []);
});

test('plans no end reminder for an all-day event, a muted calendar or a 5 min meeting', () => {
  const events = [
    { title: 'Holiday', start: 1767225600, end: 1767312000, allDay: true, calendar: 'Holidays' },
    { title: 'Gym', start: 1767250800, end: 1767254400, allDay: false, calendar: 'Home' },
    block('Quick call', 1767261600, 1767261900)
  ];

  assert.deepEqual(
    reminders(events, { endLeadS: 300, skipAllDay: false, mutedCalendars: ['Home'] }), []);
});

test('meetings that end in the same minute share one end reminder', () => {
  assert.deepEqual(reminders([
    block('Budget review', 1767236400, 1767240000),
    block('Team standup', 1767238200, 1767240000)
  ], { endLeadS: 0 }), [['Budget review +1', 1767240000, 1767240000]]);
});

test('a start alarm within 60 s replaces the end reminder', () => {
  const backToBack = [
    block('Budget review', 1767236400, 1767240000),
    block('Team standup', 1767240000, 1767241800)
  ];
  const last = ['Team standup', 1767241800, 1767241800];

  assert.deepEqual(reminders(backToBack, { endLeadS: 0, leadS: 0 }), [last]);
  assert.deepEqual(reminders(backToBack, { endLeadS: 0, leadS: 60 }), [last]);
  // Also after that start alarm rang, 59 s before the end.
  assert.deepEqual(reminders(backToBack, { endLeadS: 0, leadS: 60 }, 1767239941), [last]);
  assert.deepEqual(reminders(backToBack, { endLeadS: 0, leadS: 300 }), [
    ['Budget review', 1767240000, 1767240000], last
  ]);
});

test('sends the end reminder beside a late alarm, which may not ring', () => {
  // 5 min lead: the alarm of Team standup rang at 1767239700, 100 s ago.
  const plan = buildPlan([
    block('Budget review', 1767236400, 1767240000),
    block('Team standup', 1767240000, 1767241800)
  ], 1767239800, { endLeadS: 0, leadS: 300 });

  assert.deepEqual(plan.alarms.slice(0, 2), [
    { alarmTime: 1767240000, meetingStart: 1767240000, title: 'Team standup' },
    { alarmTime: 1767240000, meetingEnd: 1767240000, title: 'Budget review' }
  ]);
});

test('end reminders fill the slots that start alarms leave', () => {
  const events = [];
  for (let i = 1; i <= 4; i += 1) events.push(block('M' + i, NOW + i * 7200, NOW + i * 7200 + 3600));

  assert.deepEqual(buildPlan(events, NOW, { endLeadS: 0 }).alarms.map((a) => [a.title, a.alarmTime]), [
    ['M1', 1767232740],
    ['M1', 1767236400],
    ['M2', 1767239940],
    ['M2', 1767243600],
    ['M3', 1767247140],
    ['M4', 1767254340]
  ]);
});

test('on a full day, the next end reminder takes the slot of the 6th start alarm', () => {
  const events = [];
  for (let i = 1; i <= 7; i += 1) events.push(block('M' + i, NOW + i * 1200, NOW + i * 1200 + 600));

  const result = dryRun(events, NOW, { endLeadS: 0 });

  assert.deepEqual(result.alarms.map((a) => [a.title, a.alarmTime]), [
    ['M1', 1767226740],
    ['M1', 1767227400],
    ['M2', 1767227940],
    ['M3', 1767229140],
    ['M4', 1767230340],
    ['M5', 1767231540]
  ]);
  assert.deepEqual(result.rows.map((r) => r.reason), [null, null, null, null, null, 'full', 'full']);
  assert.deepEqual(result.rows.map((r) => r.endReminderTime), [1767227400, null, null, null, null, null, null]);
  // The refresh comes right after the 5th start alarm, before the 6th at 1767232740.
  assert.equal(result.refreshTime, 1767231660);
});

test('six start alarms before the next end keep every slot', () => {
  const events = [block('Workshop', NOW - 3600, NOW + 36000)];
  for (let i = 1; i <= 6; i += 1) events.push(block('M' + i, NOW + i * 600, NOW + 36000));

  assert.deepEqual(buildPlan(events, NOW, { endLeadS: 0 }).alarms.map((a) => a.title),
    ['M1', 'M2', 'M3', 'M4', 'M5', 'M6']);
});

test('encodes an end reminder with MEETING_END in place of MEETING_START', () => {
  const messages = planMessages(buildPlan([block('Budget review', 1767222000, 1767229200)], NOW, { endLeadS: 120 }));

  assert.deepEqual(messages, [
    { ALARM_INDEX: 0, ALARM_TIME: 1767229080, MEETING_END: 1767229200, TITLE: 'Budget review' },
    { SYNC_DONE: 1, ALARM_COUNT: 1, REFRESH_TIME: NEXT_SLOT }
  ]);
});
