# Main screen

When the user opens Meeting Alarm, the watch shows the upcoming alarms of the stored plan under the header "Meeting alarms". Each row shows the meeting title and its start time. A footer shows the sync state and, added in v1.1.0, the next sync time. With alarms off (added in v1.1.0), the app shows the off screen instead ([off-state.md](./off-state.md)). A long press of Select fires the test alarm ([test-alarm.md](./test-alarm.md)); added in v1.2.0, a long press of Down opens the Vibrations screen, also on the off screen ([vibration-picker.md](./vibration-picker.md)).

## Sub-features

- `main-list` one row per planned alarm: title and meeting start time, soonest first. At most 6 rows (7 before v1.1.0).
- `main-empty` an empty plan shows one row, "No meetings planned".
- `main-footer` the footer reads "Syncing…" during a sync, then "Synced <time> · next <time>" (the next sync is added in v1.1.0; v1.0.0 shows "Synced HH:MM"), the phone error text, or "Not synced yet".
- `main-vibrations` added in v1.2.0: a long press of Down opens the Vibrations screen; a short press still scrolls the list.
- `main-next-sync` added in v1.1.0: the next sync time is on the clock of the chosen interval (on the hour for 1 h; on :00 or :30 for 30 min), inside or outside active hours as set in the settings page. When 6 alarms fill the plan, it is right after the 6th alarm.

## How to get to it (user POV)

- Open Meeting Alarm from the watch launcher.
- `pebble install` opens the app after the install.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md).

- **List.** After `$H up` and the `Sync: committed` line, run `$H shot main`. The header is "Meeting alarms". The rows match the `<m> alarms` count in the `pkjs> Meeting Alarm:` log line, with the emulator sample titles (for example "Design review", "Lunch with Sam"). The footer reads "Synced <time> · next <time>".
- **Next sync.** With no saved settings, the emulator's phone side plans with the defaults (earlier runs may have saved others with the settings recipe; the page shows them): active hours 8:00 AM to 5:00 PM, every 1 h inside, every 3 h outside. Compare the footer's next time with the `refresh at <unix>` value of the `Sync: committed` line (convert it to the emulator's local time). They are equal. When 6 alarms fill the plan, the next sync is right after the 6th alarm instead of on the clock.
- **Footer during sync.** Run `$H shot syncing` within 2 s of the install. The footer reads "Syncing…". Optional: a sync usually takes about 3 s.
- **Empty state.** The emulator's sample calendar is never empty, so this sub-feature is `watch only` (a phone calendar with no events in the next 7 days).
- **Footer fit.** Read the `main` screenshot: the whole footer text shows, not cut at the screen edge.
- **Vibrations.** `$H press down 1000`, then `$H shot vibes`: the Vibrations screen ([vibration-picker.md](./vibration-picker.md)). `$H press back` returns to the main screen.
- **Proof.** The screenshot and the `Sync: committed` line.

## Gotchas

- The emulator sample events move with the clock. Assert the count from the log line, not fixed titles.
- Back on the main screen exits to the watchface, not to the launcher.
- The phone side plans from the host clock, not the watch clock. After `$H set-time`, the next sync time in the footer follows the host clock.
