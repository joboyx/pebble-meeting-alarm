# Launcher glance

In the watch launcher, the Meeting Alarm entry shows the next meeting. After v1.2.0 the countdown comes first and the launcher counts down by itself through a `time_until` template: "in 25 min · <title>", "in 1 h 55 · <title>" (minutes round up, as on the main list), and 24 h or more ahead "<weekday> <time> · <title>". Up to v1.2.0 it showed "Next <when> <title>". After the last alarm, or with an empty plan, it shows "No meetings". A commit writes the glance. Added in v1.1.0: with alarms off, the glance shows only "Alarms off".

## Sub-features

- `glance-next` "in <countdown> · <title>" for the next meeting, then the following one after it starts.
- `glance-countdown` the countdown moves while the app is closed, and equals the pill on the main list.
- `glance-empty` "No meetings" when no alarm is left.
- `glance-off` added in v1.1.0: a settings message with alarms Off replaces every slice with one "Alarms off" slice (no expiry). The next commit with alarms on writes the alarm slices again.

## How to get to it (user POV)

- From the watchface, press Select to open the launcher, then scroll with Up and Down to Meeting Alarm.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md), with a `Sync: committed` line.

- **Open the launcher.** Run `$H press back` (to the watchface), `$H press select`, then `$H shot launcher`. Scroll with `$H press down` and `$H shot launcher-<n>` until the Meeting Alarm entry is selected. On an emulator with only this app installed, Meeting Alarm is the first entry and is selected at once.
- **Launcher icon.** The entry shows the calendar page with alarm waves from `resources/images/launcher-icon-25.png` at its left, selected or not. The launcher draws the shape in its own colour (gray on 2026-12-11), not in the PNG's colour.
- **Next alarm.** The selected entry shows "in <n> min · <title>" with the first row of the main screen (emulator sample data). A 2026-12-12 run showed "in 43 min · Design review" while the main list pill read "in 43 min".
- **Countdown.** Take a second launcher shot a minute later without opening the app: the countdown dropped by one minute. The template string and its 150-byte limit are covered by the host C tests (`ui_test`).
- **Alarms off.** Turn alarms off with the settings recipe ([../SKILL.md](../SKILL.md) step 5) and wait for `Sync: alarms off; every wakeup cancelled`. Open the launcher as above: the entry shows "Alarms off". Turn alarms on again afterwards.
- **Proof.** The launcher screenshot next to the main-screen screenshot.

## Gotchas

- 2026-12-11: the open recipe and the icon check ran on the emulator. The glance text of the selected entry scrolls, so a screenshot can show only part of a long one ("t 12:00 AM Design review" before v1.2.0). Take a second shot to read the start.
- Back from the app goes to the watchface, not to the launcher.
