# Meeting alarm

Before each planned meeting, a wakeup opens the app and rings: after v1.2.0 the alarm screen of [alarm-screen.md](./alarm-screen.md) (start time, "starts in <n> min", the title, action bar); up to v1.2.0 an orange screen with the title, "Starts HH:MM" and a button hint. A button dismisses the alarm, and the app closes after its sync. A missed ring shows the "Missed" screen. In v1.0.0 the lead is a fixed 1 minute, the ring is Reveille for up to 2 minutes with the backlight on, and the hint reads "Any button: dismiss". Added in v1.1.0: the settings page sets the lead (0, 1, 2, 5 or 10 min), the vibration, the ring limit, the pause and the backlight; calendars switched off and (by default) all-day events never ring; and with Snooze on, Up snoozes ([snooze.md](./snooze.md)) and the hint names it.

## Sub-features

- `alarm-wakeup` the watch wakes the app at the meeting start minus the lead time and rings.
- `alarm-dismiss` a button dismisses (any button with Snooze off; Back, Select or Down with Snooze on), then the app exits within 10 s or when its sync ends.
- `alarm-late` a meeting first synced after its lead time rings at its start; a meeting that already rang does not ring again.
- `alarm-merged` meetings that start in the same minute ring once, titled `<first title> +N`.
- `alarm-feel` added in v1.1.0: the ring uses the saved vibration, stops at the saved "Ring for up to" limit, pauses the saved time between rounds, and lights the backlight only with "Flash backlight" on.
- `alarm-filter` added in v1.1.0: a meeting in a calendar switched off, or an all-day event with "Skip all-day events" on, never rings.

## How to get to it (user POV)

- Have a meeting in a phone calendar that the Calendar plugin reads, and open the app once so it syncs. Wait for the meeting.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md).

- **Wakeup.** Reproduced on the `gabbro` emulator in real time, not on `emery` (see the gotchas in [../SKILL.md](../SKILL.md)). For `emery`, report `watch only`. On the watch: add a meeting 5 minutes ahead, open the app, and check that the list shows it. Then wait, and ask the operator whether the watch rang at the start minus the lead (1 minute by default).
- **Dismiss.** On the watch, the operator presses a button other than Up (or any button with Snooze off). The app closes within about 10 s.
- **Late.** On the emulator, open the app for the first time less than 90 s before the sample event starts (lead 1 minute): the list shows it with "at start" on the alarm line. The ring, and no second ring at the start after a normal ring, are `watch only`: with a 5 minute lead, add a meeting 3 minutes ahead and open the app; it rings at its start. Then let a meeting ring on time, dismiss it, and check that nothing rings at its start.
- **Merged title.** Covered by the planner unit tests (`npm test`). On the watch: two meetings in the same minute show one row `<title> +1`.
- **Feel.** `watch only`. Save a vibration other than Reveille, a 30 s limit and the backlight off, then let a meeting ring: the operator confirms the rhythm changed, the ring stops after about 30 s, and the backlight stays off. The test alarm from **Save and test on watch** rings the same way ([test-alarm.md](./test-alarm.md)).
- **Filter.** Planner unit tests (`npm test`) cover the muted calendar and the all-day switch. On the watch: switch a calendar off and save; its meetings leave the main list ([settings-page.md](./settings-page.md)).
- **Proof.** `pebble logs --phone <ip>` output and the operator's answers in `$EV/operator.txt`.

## Gotchas

- On the emulator, a forward `emu-set-time` to just before a wakeup did not fire it. A later clock change showed "While your Pebble was off wakeup events occurred for: Meeting Alarm" and launched the app for the missed alarm. That is the missed-wakeup path, not the on-time ring.
- The alarm path writes no log line. Prove it with the screen.
- With a 0 min lead the meeting has already started when it rings, so Up dismisses too.
