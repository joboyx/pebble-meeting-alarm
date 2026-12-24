# End reminder

Added after v1.10.0. Off by default. With "Remind at the end of a meeting" set to At the end, 2 min before or 5 min before, a wakeup opens a small screen with the meeting end, "ends now" or "ends in <n> min", and the title. The watch buzzes once (two short pulses). The screen closes by itself after 10 s, or on any button. It does not repeat, snooze or show a missed screen. Start alarms come first: within 60 s of one, the end reminder is left out.

## Sub-features

- `end-off` with the setting Off, the plan, the list and the alarms are the same as without the feature.
- `end-on-time` the reminder opens from the watchface at the meeting end, or 2 or 5 min before, and logs `End reminder: meeting ends at <t>`.
- `end-closes` with no button pressed, the app is gone after 10 s, or once its sync ends (20 s at most).
- `end-not-listed` the main list and the launcher glance show meetings only, never an end reminder.
- `end-back-to-back` lead 0 or 1 min and two meetings with no gap: only the start alarm of the second meeting rings.
- `end-beside-alarm` an end reminder never replaces a ringing or missed alarm screen; beside a missed one the watch only buzzes.
- `end-snooze` lead 2 min or more, two meetings with no gap, At the end: Up on the second meeting's alarm still snoozes, and at its start only the alarm rings.

## How to get to it (user POV)

- Pebble app → Meeting Alarm → gear → **Settings** → "Remind at the end of a meeting" → **Save** with Meeting Alarm open on the watch. Then wait for a meeting to end.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md), with `EMU_PLATFORM=gabbro` for the wakeup: that emulator fires wakeups in real time ([../SKILL.md](../SKILL.md) gotchas).

- **Setting and dry run.** Open the page ([../SKILL.md](../SKILL.md) step 5), pick each choice: the dry run adds "end reminder <time>" to the meetings that get one. Save: `Sync: committed <k> of <m> alarms` counts the end reminders, and the main list shows the same meetings as before.
- **Wakeup.** The emulator sample events end on the clock's half hours, so pick the choice whose time comes next, save, press Back to the watchface and wait. Expect `End reminder: meeting ends at <t>` at the planned second, then the watchface again without a press.
- **Slots, back-to-back and snooze rules.** Unit tests: `npm test` (planner) and `npm run test:c` (`test_end_reminder`, `test_end_reminder_and_snooze`).
- **Feel.** `watch only`: the operator feels two short pulses, clearly different from the start alarm.

## Gotchas

- "Up to 6 alarms" counts end reminders. On a full day only the next one is planned; the sync after each ring plans the one after it.
- On the `emery` emulator the wakeup does not fire. Prove the screen there with a layout check only, and the wakeup on `gabbro`.
