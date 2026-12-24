# Calendar sync

Each launch of the app asks the phone for a new plan. The phone reads the Pebble app's Calendar plugin, plans at most 6 alarms (7 before v1.1.0) plus a refresh time, and sends them. Added in v1.1.0: it plans with the settings saved in the settings page, or the defaults when none are saved. The watch commits the plan (wakeups, storage, glance) only when the plan is complete. The message contract is `docs/protocol.md`.

## Sub-features

- `sync-commit` the phone sends the plan and the watch commits it.
- `sync-hold` a plan that arrives within 35 s before a stored alarm or snooze is not committed, so the ring stays; the ring starts the next sync.
- `sync-phone-away` with no phone, the watch retries `REQUEST_SYNC` every 3 s, 10 times, and keeps the old plan.
- `sync-error` a phone error (no Calendar permission, no plugin, timeout) shows its text in the footer and keeps the old plan.
- `sync-real-calendar` the real phone calendar becomes the alarm list.

## How to get to it (user POV)

- Open the app. A wakeup launch also syncs.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md).

- **Commit.** Run `$H up`, then `$H wait 'Sync: committed' 60`. The log has `pkjs> Meeting Alarm: <n> events, <m> alarms, refresh at <unix>` and then `Sync: committed <k> of <m> alarms, refresh at <unix>` with the same refresh time. `<k>` is lower than `<m>` only with a `refused` or `already rang` line before it.
- **Hold.** Needs a stored alarm less than 35 s away on the host clock (the SDK sample event starts on the next full hour, so its alarm is 1 minute before the hour). About 20 s before that alarm, leave the app with `$H press back` and open it from the launcher with `$H press select`. The log has `Sync: an alarm is about to ring; kept old plan`, no new `Sync: committed`, and the list still shows the meeting. The ring itself is `watch only`.
- **Phone away.** Not driven yet. The path is: `$H press back` (exit), `$H phone-off`, `$H qemu-logs`, open the app from the launcher with `$H press select` and the Up and Down buttons, then `$H wait 'no answer from the phone after 10 tries' 45`. Report `not run` until a run proves it, then fix this line.
- **Error.** The emulator gives no way to make the Calendar plugin fail. This is `watch only` (turn the app's Calendar permission off in the phone's Pebble app).
- **Real calendar.** `watch only`: install on the watch, open the app, and compare the list with the phone calendar for the next 7 days.
- **Proof.** The two log lines and the main-screen screenshot.

## Gotchas

- `pebble emu-bt-connection --connected no` does not block AppMessage in the emulator. Use `$H phone-off`.
- After `phone-off`, never run `pebble ... --emulator emery` by hand: it starts a second emulator. Use `$H`, which talks to QEMU directly.
- The phone plans from the host clock, not the watch clock. After `$H set-time`, a sync can plan alarms that the watch refuses (`Sync: alarm <i> at <t> refused: -4; left out`).
