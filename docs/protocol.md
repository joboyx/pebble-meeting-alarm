# Watch ↔ phone protocol

The phone (PebbleKit JS, `src/pkjs/`) computes the full alarm plan from the calendar and the saved settings. The watch only stores the plan and the alarm settings, and schedules wakeups from the plan.

## Message keys

Declared in `package.json` → `pebble.messageKeys`; in C use `MESSAGE_KEY_<NAME>`. The SDK numbers them from 10000 in that order, so new keys go at the end.

| Key             | Direction     | Type   | Value                                                       |
| --------------- | ------------- | ------ | ----------------------------------------------------------- |
| `REQUEST_SYNC`  | watch → phone | int    | any (`1`); asks for a new plan                              |
| `ALARM_INDEX`   | phone → watch | int    | position of the alarm in the plan, `0`‥`5`                  |
| `ALARM_TIME`    | phone → watch | int    | unix seconds of the wakeup = `MEETING_START` − the lead time, or `MEETING_START` for a late alarm; `MEETING_END` − `endLeadS` for an end reminder |
| `MEETING_START` | phone → watch | int    | unix seconds of the meeting start                           |
| `TITLE`         | phone → watch | string | UTF-8, at most 48 bytes (buffer of 49 with the terminator)  |
| `SYNC_DONE`     | phone → watch | int    | `1`; marks the last message of a plan                       |
| `ALARM_COUNT`   | phone → watch | int    | number of alarms in the plan, `0`‥`6`                       |
| `REFRESH_TIME`  | phone → watch | int    | unix seconds of the refresh wakeup                          |
| `SYNC_ERROR`    | phone → watch | string | short reason, at most 32 bytes (for example `Calendar access denied`) |
| `ENABLED`       | phone → watch | int    | `1` alarms on, `0` off; marks the settings message          |
| `PATTERN`       | phone → watch | int    | vibration id: `0` Reveille, `1` Pulse, `2` Jackhammer, `3` Heartbeat, `4` Nudge (`src/c/pattern.c`) |
| `RING_S`        | phone → watch | int    | the ring stops by itself after this many seconds            |
| `GAP_MS`        | phone → watch | int    | pause between two rounds of the pattern, in ms              |
| `BACKLIGHT`     | phone → watch | int    | `1`: backlight on while it rings                            |
| `SNOOZE`        | phone → watch | int    | `1`: Up snoozes the alarm to the meeting start              |
| `TEST_ALARM`    | phone → watch | int    | `1`; ring one test alarm now                                |
| `PATTERN_PICK`  | watch → phone | int    | a `PATTERN` id the user picked on the Vibrations screen; the phone saves it as `pattern` |
| `MEETING_END`   | phone → watch | int    | unix seconds of the meeting end; in place of `MEETING_START`, it marks an end reminder |

All times are integer unix seconds (UTC), sent as int32.

## Sequence

1. On every launch (user launch and wakeup launch) the watch sends `{REQUEST_SYNC: 1}`.
2. The phone replies with the **settings message** first:
   ```text
   {ENABLED, PATTERN, RING_S, GAP_MS, BACKLIGHT, SNOOZE}
   ```
   With alarms off, that is the whole reply. With alarms on, the phone reads the Calendar plugin once and then sends **one** of:
   - **Plan**: one message per alarm, in alarm-time order, then a final message:
     ```text
     {ALARM_INDEX: 0, ALARM_TIME, MEETING_START, TITLE}
     {ALARM_INDEX: 1, ALARM_TIME, MEETING_END, TITLE}      (an end reminder)
     ...
     {SYNC_DONE: 1, ALARM_COUNT: n, REFRESH_TIME}
     ```
     An empty calendar sends only the final message, with `ALARM_COUNT: 0`.
   - **Error**: `{SYNC_ERROR: "<reason>"}` when the plugin is missing, the app has no Calendar permission, or the plugin does not answer in 20 s.
3. The phone sends each message only after the watch ACKs the previous one (3 tries per message).
4. When the settings page saves, the phone runs the same reply without a `REQUEST_SYNC`. After "Save and test on watch" it sends `{TEST_ALARM: 1}` last. A save while a sync runs starts another sync when that one ends. These messages reach the watch only while Meeting Alarm runs on it; otherwise the saved settings apply at the next sync.

## Watch rules

- Store the settings message at once. `ENABLED: 0` turns alarms off: cancel every wakeup of the app (alarms, snooze, refresh), store an empty plan, set the glance to "Alarms off", and end the sync. The main screen then shows "Alarms are off" and "Turn them on in the Pebble app settings". No wakeup is left, so nothing syncs until the user opens the app.
- Buffer the alarm messages by `ALARM_INDEX`. On `SYNC_DONE`, commit only when indexes `0`‥`ALARM_COUNT − 1` all arrived; otherwise keep the old plan.
- Hold: while a stored alarm or the pending snooze rings within 35 s, a complete plan is not committed and the old plan stays. The phone plans no alarm within 30 s of now, so the new plan lacks that ring and a commit would cancel it. Each ring starts a sync, which brings the new plan.
- Record the start of each meeting that rings (the newest 6). A commit leaves out an alarm at the start of a meeting that already rang.
- A commit leaves out an end reminder within 60 s of the pending snooze or of a start alarm that will ring (not one left out as already rung).
- Commit = cancel the app's old wakeups, schedule the pending snooze again (a snooze whose time passed is dropped), schedule each `ALARM_TIME`, then schedule the refresh, moved forward until it is at least 60 s from the snooze, and persist the plan.
- A refresh wakeup is used up when it fires. Before it syncs, a refresh launch schedules a fallback refresh at now + 20 min, moved forward until it is at least 60 s from every stored alarm time, meeting start and the snooze, and stores it as the plan's refresh time. A failed sync keeps it; a commit replaces it.
- On `SYNC_ERROR`, keep the old plan and wakeups.
- When the phone is not connected, nothing arrives: keep the old plan.
- Re-send `REQUEST_SYNC` every 3 s, up to 10 tries, until the first phone message arrives. An outbox failure alone is not enough: a request sent before the phone JS is ready can be acknowledged and then dropped. The phone ignores a `REQUEST_SYNC` that arrives while its own sync runs.
- `TEST_ALARM` rings the test alarm ("Test alarm", the vibration name and the ring limit) with the stored settings, as a Select long press does.

## Vibration picker

The settings page cannot make the watch vibrate while it is open, so the watch has its own picker: a long press of Down on the main screen (also on the off screen) opens the Vibrations screen.

- Select plays one round of the selected pattern at once (the steps of `src/c/pattern.c`, no repeat and no pause), and stops a preview that still plays. Back stops it too.
- A long press of Select sends `{PATTERN_PICK: <id>}`. The phone's settings are the source of truth (every sync sends them again), so the watch stores the pattern only when the phone ACKs the message. Then a check marks the row and the screen shows "Using <name>". When the message cannot be sent or gets no ACK, the screen shows "Not saved: phone not connected" and the stored pattern stays.
- The phone saves the id as `pattern` in the saved settings, as a page save does, and starts no sync. It rejects an id that is not a `PATTERN` id.

## Alarm and snooze

- The alarm rings the stored pattern, repeated with the stored pause, until a button or the ring limit. The backlight stays on while it rings only when `BACKLIGHT` is `1`. A touch does not dismiss.
- With `SNOOZE: 1`, Up snoozes: a wakeup (cookie `101`) at the meeting start rings the same meeting again; the other buttons dismiss. The watch records the snoozed alarm, so the snooze launch can show it.
- No snooze is offered, and Up dismisses, when the alarm already rings at the meeting start (lead 0, or the snooze itself) or the meeting starts within 30 s.
- The watch keeps one snoozed alarm. A snooze is refused while another snooze is still pending, or when it is within 60 s of another pending wakeup of the app (an alarm still ahead, or the refresh): the screen shows "Can't snooze: another alarm is due" and keeps ringing until a button dismisses it.
- 6 alarms + 1 snooze + 1 refresh = the 8 wakeups an app can have.

## End reminder

Off by default (`endLeadS: -1`). It uses an alarm slot and its wakeup cookie, and is never listed on the main screen or in the glance.

- It shows the meeting end, "ends in 5 min" or "ends now", and the title, buzzes once (two short pulses) and closes after 10 s or on any button. No repeat, no snooze, no missed screen. The app then exits after its sync, as after a dismissed alarm.
- It never replaces the alarm screen. While an alarm rings it does nothing; beside a missed alarm it only buzzes.
- It gives way to a snooze: when Up snoozes to a time within 60 s of an end reminder, the watch schedules the stored plan again without that reminder.
- It is scheduled without the system's "wakeup missed" message.

## Plan guarantees (phone side)

The plan already respects the Wakeup API limits (8 wakeups per app, a one-minute window on either side of each wakeup; this app also keeps every wakeup more than 30 s from now):

- Events of a calendar in `mutedCalendars` are left out. Calendars are matched by name, so two calendars with the same name are on or off together.
- All-day events are left out while `skipAllDay` is on.
- Meetings that start 30 s or less from now are left out (no wakeup is planned that close).
- A meeting whose lead time is 30 s or less from now, or already passed (it was added or moved late), rings at its start: `ALARM_TIME` = `MEETING_START`. The phone does not know which meetings rang, so it also plans this late alarm for a meeting that rang on time; the watch leaves that one out.
- Meetings that start in the same minute become one alarm titled `<first title> +N`.
- `ALARM_TIME` = meeting start − `leadS`, except for late alarms. Alarm times are sorted and at least 60 s apart; an alarm closer than 60 s to a kept one is left out. Alarms on time are kept first, so a late alarm never takes the place of one on time.
- End reminders (`endLeadS` ≥ 0) ring at meeting end − `endLeadS`. None for an event of a muted calendar, an all-day event, or a time that is 30 s or less from now or not after the meeting start. A running meeting still gets one: the plugin returns events until they end. Meetings that end in the same minute share one, titled `<first title> +N`.
- An end reminder within 60 s of a meeting's start − `leadS` is left out: that start alarm marks the moment, also when it already rang. The phone sends an end reminder beside a late alarm, because only the watch knows whether the late alarm rings.
- Start alarms take the slots first; end reminders get the slots they leave, soonest first. When there are 6 start alarms or more, the soonest end reminder takes the 6th slot if it comes before the 5th start alarm. The refresh after the 5th start alarm brings the 6th back, or any sync before it; with the phone away the whole time, that 6th alarm does not ring, as the 7th does not with end reminders off.
- At most 6 alarms; the other 2 wakeup slots are the snooze and the refresh.
- `REFRESH_TIME` = the earlier of the next sync slot and (6th alarm + 60 s, only when 6 alarms were kept), moved forward until it is at least 60 s from every alarm time and every meeting start (a snooze rings at a meeting start).
- Sync slots run on the local clock: from `activeStart`, every `activeEveryS` until `activeEnd`; from `activeEnd`, every `outsideEveryS` until the next `activeStart`. An `activeEnd` at or before `activeStart` crosses midnight. The next slot is the first one more than 30 s after now.

The one-minute window applies only between this app's own wakeups (PebbleOS skips other apps' entries in that check). The watch still checks each `wakeup_schedule()` result: when it refuses an alarm (in practice an invalid time, because the alarm time passed before a delayed plan arrived, or the pending snooze is within 60 s), the watch logs it and leaves that alarm out of the stored plan, the alarm list and the glance, so it never shows an alarm that will not ring.

## Settings page

The page is `src/settings/settings.html`. `pebble build` runs `scripts/build-settings-page.js` first, which writes `src/pkjs/settings_page.js` (not committed): the page with `src/pkjs/plan.js` and the pattern tables of `src/c/pattern.c` inlined, so the page's dry run runs the phone's own planner.

1. The Pebble app sends `showConfiguration`. The phone reads the Calendar plugin and calls `Pebble.openURL('data:text/html;charset=utf-8,' + <page with its input>)`. The input is `{settings, events, error}`: the saved settings with defaults filled in, the events of the next 7 days (`{title, start, end, allDay, calendar}`), and the calendar read error or `null`.
2. The page lists the calendar names seen in the events plus the muted names (the plugin has no call that lists calendars), and shows the dry run: the next alarms and the next sync with the current choices.
3. **Save** or **Save and test on watch** navigates to `pebblejs://close#<URL-encoded JSON>`; under `pebble emu-app-config` it goes to the `return_to` URL instead. The JSON holds every key below plus `test` (`true` for the test).
4. On `webviewclosed` the phone keeps only the keys below, saves them in `localStorage` (key `settings`) and syncs. A page closed with no result changes nothing.
5. A `PATTERN_PICK` from the watch changes `pattern` in the same saved settings, so the page shows the picked pattern next time it opens.

| Key             | Default   | Values on the page                                       |
| --------------- | --------- | -------------------------------------------------------- |
| `enabled`       | `true`    | on / off                                                 |
| `mutedCalendars`| `[]`      | names of the calendars that do not ring                  |
| `leadS`         | `60`      | `0`, `60`, `120`, `300`, `600`                           |
| `endLeadS`      | `-1`      | `-1` (off), `0` (at the end), `120`, `300`               |
| `skipAllDay`    | `true`    | on / off                                                 |
| `pattern`       | `0`       | a `PATTERN` id                                           |
| `ringS`         | `120`     | `30`, `60`, `120`, `300`                                 |
| `gapMs`         | `2000`    | `1000`, `2000`, `5000`                                   |
| `backlight`     | `true`    | on / off                                                 |
| `snooze`        | `true`    | on / off                                                 |
| `activeStart`   | `"08:00"` | `"HH:00"`                                                |
| `activeEnd`     | `"17:00"` | `"HH:00"`                                                |
| `activeEveryS`  | `3600`    | `1800`, `3600`, `7200`, `10800`                          |
| `outsideEveryS` | `10800`   | `10800`, `21600`                                         |

A phone with no saved settings plans with the defaults (`DEFAULT_SETTINGS` in `src/pkjs/plan.js`). The watch keeps its own copy of the alarm settings (`src/c/store.c`) with the same defaults.

## Calendar source

The phone subscribes to the Pebble app's built-in Calendar plugin:

```js
Pebble.subscribeToSource({
  category: 'calendar', item: 'event',
  properties: ['name', 'starts_at', 'ends_at', 'all_day', 'calendar'],
  limit: 50,
  onData: function (envelope) { /* envelope.instances[] */ },
  onError: function (error) { /* error.code, error.message */ }
});
```

It takes the first envelope, then unsubscribes. The plugin returns enabled calendars' events within 7 days, soonest first; `calendar` is the name of the event's calendar. When the phone OS denies calendar access, the plugin returns an empty list, not an error: the watch then gets an empty plan.
