# Watch ↔ phone protocol

The phone (PebbleKit JS, `src/pkjs/`) computes the full alarm plan. The watch only stores the plan and schedules wakeups from it.

## Message keys

Declared in `package.json` → `pebble.messageKeys`; in C use `MESSAGE_KEY_<NAME>`.

| Key             | Direction     | Type   | Value                                                       |
| --------------- | ------------- | ------ | ----------------------------------------------------------- |
| `REQUEST_SYNC`  | watch → phone | int    | any (`1`); asks for a new plan                              |
| `ALARM_INDEX`   | phone → watch | int    | position of the alarm in the plan, `0`‥`6`                  |
| `ALARM_TIME`    | phone → watch | int    | unix seconds of the wakeup = `MEETING_START` − 60           |
| `MEETING_START` | phone → watch | int    | unix seconds of the meeting start                           |
| `TITLE`         | phone → watch | string | UTF-8, at most 48 bytes (buffer of 49 with the terminator)  |
| `SYNC_DONE`     | phone → watch | int    | `1`; marks the last message of a plan                       |
| `ALARM_COUNT`   | phone → watch | int    | number of alarms in the plan, `0`‥`7`                       |
| `REFRESH_TIME`  | phone → watch | int    | unix seconds of the refresh wakeup                          |
| `SYNC_ERROR`    | phone → watch | string | short reason, at most 32 bytes (for example `Calendar access denied`) |

All times are integer unix seconds (UTC), sent as int32.

## Sequence

1. On every launch (user launch and wakeup launch) the watch sends `{REQUEST_SYNC: 1}`.
2. The phone reads the Calendar plugin once and replies with **one** of:
   - **Plan**: one message per alarm, in alarm-time order, then a final message:
     ```text
     {ALARM_INDEX: 0, ALARM_TIME, MEETING_START, TITLE}
     {ALARM_INDEX: 1, ...}
     ...
     {SYNC_DONE: 1, ALARM_COUNT: n, REFRESH_TIME}
     ```
     An empty calendar sends only the final message, with `ALARM_COUNT: 0`.
   - **Error**: `{SYNC_ERROR: "<reason>"}` when the plugin is missing, the app has no Calendar permission, or the plugin does not answer in 20 s.
3. The phone sends each message only after the watch ACKs the previous one (3 tries per message).

## Watch rules

- Buffer the alarm messages by `ALARM_INDEX`. On `SYNC_DONE`, commit only when indexes `0`‥`ALARM_COUNT − 1` all arrived; otherwise keep the old plan.
- Commit = cancel the app's old wakeups, schedule each `ALARM_TIME`, then schedule `REFRESH_TIME` (the 8th wakeup slot), and persist the plan.
- A refresh wakeup is used up when it fires. Before it syncs, a refresh launch schedules a fallback refresh at now + 20 min, moved forward until it is at least 60 s from every stored alarm. A failed sync keeps it; a commit replaces it.
- On `SYNC_ERROR`, keep the old plan and wakeups.
- When the phone is not connected, nothing arrives: keep the old plan.
- Re-send `REQUEST_SYNC` every 3 s, up to 10 tries, until the first phone message arrives. An outbox failure alone is not enough: a request sent before the phone JS is ready can be acknowledged and then dropped. The phone ignores a `REQUEST_SYNC` that arrives while its own sync runs.

## Plan guarantees (phone side)

The plan already respects the Wakeup API limits (8 wakeups per app, none within 30 s of now, a one-minute window on either side of each wakeup):

- All-day events are left out.
- Meetings that start 90 s or less from now are left out (their wakeup would be within 30 s of now).
- Meetings that start in the same minute become one alarm titled `<first title> +N`.
- Alarm times are sorted and at least 60 s apart; a later alarm closer than 60 s is left out.
- At most 7 alarms; the 8th slot is for `REFRESH_TIME`.
- `REFRESH_TIME` = the earlier of now + 3 h and (7th alarm + 60 s, only when 7 alarms were kept), moved forward until it is at least 60 s from every alarm.

The one-minute window applies only between this app's own wakeups (PebbleOS skips other apps' entries in that check), and the plan already keeps them 60 s apart. The watch still checks each `wakeup_schedule()` result: when it refuses an alarm (in practice an invalid time, because the alarm time passed before a delayed plan arrived), the watch logs it and leaves that alarm out of the stored plan, the alarm list and the glance, so it never shows an alarm that will not ring.

## Calendar source

The phone subscribes to the Pebble app's built-in Calendar plugin:

```js
Pebble.subscribeToSource({
  category: 'calendar', item: 'event',
  properties: ['name', 'starts_at', 'all_day'],
  limit: 50,
  onData: function (envelope) { /* envelope.instances[] */ },
  onError: function (error) { /* error.code, error.message */ }
});
```

It takes the first envelope, then unsubscribes. The plugin returns enabled calendars' events within 7 days, soonest first. When the phone OS denies calendar access, the plugin returns an empty list, not an error: the watch then gets an empty plan.
