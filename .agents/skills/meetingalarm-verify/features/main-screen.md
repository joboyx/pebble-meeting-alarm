# Main screen

When the user opens Meeting Alarm, the watch shows the upcoming alarms of the stored plan under the header "Meeting alarms". Each row shows the meeting title and its start time. A footer shows the sync state.

## Sub-features

- `main-list` one row per planned alarm: title and meeting start time, soonest first.
- `main-empty` an empty plan shows one row, "No meetings planned".
- `main-footer` the footer reads "Syncing…" during a sync, then "Synced HH:MM", the phone error text, or "Not synced yet".

## How to get to it (user POV)

- Open Meeting Alarm from the watch launcher.
- `pebble install` opens the app after the install.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md).

- **List.** After `$H up` and the `Sync: committed` line, run `$H shot main`. The header is "Meeting alarms". The rows match the `<m> alarms` count in the `pkjs> Meeting Alarm:` log line, with the emulator sample titles (for example "Design review", "Lunch with Sam"). The footer reads "Synced HH:MM".
- **Footer during sync.** Run `$H shot syncing` within 2 s of the install. The footer reads "Syncing…". Optional: a sync usually takes about 3 s.
- **Empty state.** The emulator's sample calendar is never empty, so this sub-feature is `watch only` (a phone calendar with no events in the next 7 days).
- **Proof.** The screenshot and the `Sync: committed` line.

## Gotchas

- The emulator sample events move with the clock. Assert the count from the log line, not fixed titles.
- Back on the main screen exits to the watchface, not to the launcher.
