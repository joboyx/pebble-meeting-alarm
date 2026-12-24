# Settings page

Added in v1.1.0. The user opens Meeting Alarm's settings in the Pebble app on the phone and picks which calendars ring, how long before the meeting, how the alarm feels, whether Up snoozes, when the phone syncs, and whether alarms are on at all. A dry run list shows the next alarms with the current choices. **Save** saves and closes the page; **Save and test on watch** also rings one test alarm on the watch with the saved vibration. Both start a sync. The page is one offline page bundled in the app: no website, no internet permission. The settings live on the phone (PebbleKit JS `localStorage`).

## Sub-features

- `settings-open` the gear on Meeting Alarm's page in the Pebble app, then **Settings**, opens the page with the saved choices, or the defaults on first open.
- `settings-defaults` first open: every calendar on, ring 1 min before, skip all-day events on, Reveille, ring for up to 2 min, 2 s pause, flash backlight on, Snooze on, active hours 8:00 AM to 5:00 PM, sync every 1 h in active hours, every 3 h outside, alarms On.
- `settings-calendars` one on/off switch per calendar name seen in the next 7 days of events (plus names saved earlier). An off calendar never rings. A calendar seen for the first time is on.
- `settings-lead` "Ring before the meeting": 0, 1, 2, 5 or 10 min.
- `settings-end` added after v1.10.0: "Remind at the end of a meeting": Off (default), At the end, 2 min before, 5 min before ([end-reminder.md](./end-reminder.md)). The dry run adds "end reminder <time>" to the line of the meeting.
- `settings-all-day` "Skip all-day events": on drops all-day events; off lets them ring.
- `settings-alarm-feel` Vibration (Reveille, Pulse, Jackhammer, Heartbeat, Nudge), "Ring for up to" (30 s, 1, 2 or 5 min), "Pause between repeats" (1, 2 or 5 s), "Flash backlight".
- `settings-snooze` the Snooze switch turns Up-to-snooze on the alarm screen on or off ([snooze.md](./snooze.md)).
- `settings-sync` active hours (start and end; an end at or before the start crosses midnight), the sync interval in active hours (30 min, 1, 2 or 3 h) and outside them (every 3 or 6 h). The page shows about how many sync pop-ups a day the choice gives.
- `settings-master` the "Meeting alarms" On/Off switch. Off cancels every alarm and sync on the watch ([off-state.md](./off-state.md)).
- `settings-dry-run` "Next alarms with these settings" updates live as choices change: each event shows its alarm time, or "No alarm" with the reason (calendar off, all-day event). The line under it shows the alarm slots used (of 6) and the next sync time.
- `settings-save` **Save** closes the page, saves, and the watch syncs: the main list matches the dry run.
- `settings-save-test` **Save and test on watch** does the same and the watch rings a test alarm that names the saved vibration and ring limit ([test-alarm.md](./test-alarm.md)).

## How to get to it (user POV)

- On the phone: Pebble app → Meeting Alarm → gear → **Settings**. The watch is connected and Meeting Alarm v1.1.0 or later is installed.

## Driving it with emu

Preconditions:

- Emulator: baseline from [README.md](./README.md) with the phone side up, `agent-browser` on `PATH`.
- Watch: Meeting Alarm v1.1.0 or later installed on the watch (`pebble install --phone <phone-ip> --logs`), and `pebble logs --phone <phone-ip>` writing to `$EV/logs.txt`. The phone calendar has events in the next 7 days in at least two calendars, one of them all-day. In reports, name the calendars by role ("work calendar", "personal calendar"), never by account.

**Emulator.** `pebble emu-app-config --emulator emery` opens the same page that the build bundles, with the emulator sample data as its events, and the page sends its result to the page's `return_to` URL. Run the recipe in [../SKILL.md](../SKILL.md) step 5, "Settings page on the emulator". It drives these sub-features: `settings-calendars`, `settings-lead`, `settings-all-day`, `settings-alarm-feel`, `settings-snooze`, `settings-sync`, `settings-master`, `settings-dry-run`, `settings-save`, `settings-save-test`. For each, the proof is the page screenshot after the change, the `GET /close?<json>` line in `$EV/app-config.txt`, the `pkjs> Meeting Alarm: settings saved[, test alarm asked]` and `Sync: settings on …` log lines, and the watch screenshot after the sync.

- **Emulator: Off then On.** Open the page, click the "Meeting alarms" switch, press **Save**: `Sync: alarms off; every wakeup cancelled` and the off screen ([off-state.md](./off-state.md)). Open the page again (the switch shows Off), click it, press **Save**: `Sync: committed …` and the list with the footer "✓ Synced <time>".
- **Emulator: Save and test on watch.** Pick Pulse and 1 min, press **Save and test on watch**: `pkjs> Meeting Alarm: settings saved, test alarm asked`, `Sync: settings on 1, pattern 1, ring 60 s, …`, `Test alarm`, and the alarm screen names "Vibration: Pulse · up to 1 min".

**Watch.** `settings-open` (the gear in the phone's Pebble app), `settings-defaults` on a phone with no saved settings, and the page with real calendars stay `watch only` ([../SKILL.md](../SKILL.md) step 7). Ask the operator for each step, one at a time, and write each answer to `$EV/operator.txt`.

- **Open and defaults.** On a phone with no saved settings, open the page. The operator confirms each default in `settings-defaults`.
- **Dry run.** Turn one calendar off: its events show "No alarm" with the reason. Set the lead to 5 min: alarm times move 4 min earlier. Turn "Skip all-day events" off: the all-day event gets an alarm. Each change shows at once, with no save.
- **Save.** Set the choices back as wanted and press **Save**. The page closes. On the watch, open Meeting Alarm: the list equals the dry run (same titles, same order), and the footer reads "✓ Synced <time>". The next sync on the clock of the chosen interval shows in the empty state ([main-screen.md](./main-screen.md)).
- **Save and test on watch.** Open the page, pick Pulse and 1 min, press **Save and test on watch**. The watch shows the test alarm with Pulse and 1 min named on it and rings with the Pulse rhythm ([test-alarm.md](./test-alarm.md)).
- **Saved choices.** Open the page again: it shows the choices saved last.
- **Proof.** The operator's answers, a phone screenshot of the dry run (personal data cropped or the shot kept in `$EV` only), the watch list next to it, and the sync lines in the watch log.

## Gotchas

- The dry run and the watch list come from the same planner (`buildPlan` in `src/pkjs/plan.js`). A difference between them is a bug, not a timing issue, unless a meeting started in between.
- A calendar with no event in the next 7 days is not listed until it has one (the Calendar plugin has no list call).
- After a reinstall of the Pebble app, the settings are gone: open the page and save again.
- `pebble emu-app-config` blocks until the page closes. A page left open keeps it running: close it with **Save**, or stop that `pebble` process before the next `emu-app-config`. After `$H phone-off`, it would start a second emulator.
- The emulator's phone side keeps the saved settings between runs, so the page opens with the choices of the last run, not the defaults.
- Phone screenshots show real calendar entries: keep them in `$EV` (outside the repo), never in a commit, issue or doc.
