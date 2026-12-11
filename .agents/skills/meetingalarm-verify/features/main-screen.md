# Main screen

When the user opens Meeting Alarm, the watch shows the upcoming alarms of the stored plan. After v1.2.0 the screen is redrawn: a status bar clock on top, one header per day (`TODAY`, `TOMORROW · SAT`, then the weekday), and per meeting a bell, the start time in large LECO numerals, a countdown pill within 24 h ("in 25 min", "in 1 h 55"), the title, and the alarm line ("Alarm 12:59 · 1 min before"). The countdowns move each minute, and a meeting that started leaves the list. A slim footer shows the sync state; while a sync runs, a short bar moves along its top edge. An empty plan shows an empty state, not a row. With alarms off (added in v1.1.0), the app shows the off screen instead ([off-state.md](./off-state.md)). A long press of Select fires the test alarm ([test-alarm.md](./test-alarm.md)); added in v1.2.0, a long press of Down opens the Vibrations screen, also on the off screen ([vibration-picker.md](./vibration-picker.md)). Up to v1.2.0 the list had stock rows (title, then "Fri 9:30 AM"), one "Meeting alarms" header, and the footer "Synced <time> · next <time>".

## Sub-features

- `main-list` one row per planned alarm, soonest first, under its day header: start time, countdown pill (within 24 h only), title, alarm line. At most 6 rows (7 before v1.1.0).
- `main-sections` one header per local day: `TODAY`, `TOMORROW · <weekday>`, then the weekday.
- `main-countdown` the pill counts down each minute; minutes round up, as in the launcher glance.
- `main-empty` an empty plan shows a calendar icon, "No meetings ahead" and "Next check with your calendar at <time>" (the stored refresh time), with the footer.
- `main-footer` the footer reads "Syncing with phone…" with a moving bar during a sync, then "✓ Synced <time>", "! <phone error text>", or "Not synced yet".
- `main-vibrations` added in v1.2.0: a long press of Down opens the Vibrations screen; a short press still scrolls the list.
- `main-next-sync` added in v1.1.0: the refresh time is on the clock of the chosen interval (on the hour for 1 h; on :00 or :30 for 30 min), inside or outside active hours as set in the settings page. When 6 alarms fill the plan, it is right after the 6th alarm. After v1.2.0 it shows only in the empty state.

## How to get to it (user POV)

- Open Meeting Alarm from the watch launcher.
- `pebble install` opens the app after the install.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md).

- **List.** After `$H up` and the `Sync: committed` line, run `$H shot main`. The rows match the `<m> alarms` count in the `pkjs> Meeting Alarm:` log line, with the emulator sample titles (for example "Design review", "Lunch with Sam"). The first row is selected (blue fill, black text). Each row's pill equals the minutes to its start, rounded up; the alarm line names the alarm time and the lead. A 2026-12-12 run at 12:17 AM showed `TODAY`, "1:00 AM · in 43 min · Design review · Alarm 12:59 · 1 min before" and "3:00 AM · in 2 h 43 · Lunch with Sam".
- **More rows.** The emulator's phone side has two sample calendars, "Work" and "Personal". With one muted, the list has one row. Tick both with the settings recipe ([../SKILL.md](../SKILL.md) step 5) for two rows, and mute "Personal" again afterwards if it was muted before.
- **Day sections.** The sample events fall on the host's current day, so a run shows only `TODAY`. The other headers are covered by the host C tests (`npm run test:c`, `ui_test`). On the watch: a meeting tomorrow shows under `TOMORROW · <weekday>`.
- **Countdown.** Take a second `$H shot` a minute later: the pill dropped by one minute.
- **Next sync.** In the empty state (below), compare "Next check with your calendar at <time>" with the `refresh at <unix>` value of the `Sync: committed` line (convert it to the emulator's local time). They are equal.
- **Footer during sync.** Open the app from the launcher (`$H press back`, `$H press select`, `$H press select`) and run `$H shot syncing` at once. The footer reads "Syncing with phone…" with the moving bar above its text. A sync usually takes about 3 s.
- **Empty state.** Mute every sample calendar with the settings recipe and **Save**: `Sync: committed 0 of 0 alarms`, then `$H shot empty`. Tick the calendars again afterwards.
- **Footer fit.** Read the `main` screenshot: the whole footer text shows, not cut at the screen edge.
- **Vibrations.** `$H press down 1000`, then `$H shot vibes`: the Vibrations screen ([vibration-picker.md](./vibration-picker.md)). `$H press back` returns to the main screen.
- **Proof.** The screenshot and the `Sync: committed` line.

## Gotchas

- The emulator sample events move with the clock. Assert the count from the log line, not fixed titles.
- Back on the main screen exits to the watchface, not to the launcher.
- The phone side plans from the host clock, not the watch clock. After `$H set-time`, the refresh time follows the host clock.
- Muting calendars is a settings save: read the `localStorage` gotcha in [../SKILL.md](../SKILL.md) before `$H down`.
