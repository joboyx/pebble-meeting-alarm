# Launcher glance

In the watch launcher, the Meeting Alarm entry shows the next alarm as "Next <when> <title>". After the last alarm, or with an empty plan, it shows "No meetings". A commit writes the glance. Added in v1.1.0: with alarms off, the glance shows only "Alarms off".

## Sub-features

- `glance-next` "Next <when> <title>" for the next planned alarm, then the following one after it passes.
- `glance-empty` "No meetings" when no alarm is left.
- `glance-off` added in v1.1.0: a settings message with alarms Off replaces every slice with one "Alarms off" slice (no expiry). The next commit with alarms on writes the alarm slices again.

## How to get to it (user POV)

- From the watchface, press Select to open the launcher, then scroll with Up and Down to Meeting Alarm.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md), with a `Sync: committed` line.

- **Open the launcher.** Run `$H press back` (to the watchface), `$H press select`, then `$H shot launcher`. Scroll with `$H press down` and `$H shot launcher-<n>` until the Meeting Alarm entry is selected.
- **Next alarm.** The selected entry shows "Next <when> <title>" with the first row of the main screen (emulator sample data).
- **Alarms off.** Turn alarms off with the settings recipe ([../SKILL.md](../SKILL.md) step 5) and wait for `Sync: alarms off; every wakeup cancelled`. Open the launcher as above: the entry shows "Alarms off". Turn alarms on again afterwards.
- **Proof.** The launcher screenshot next to the main-screen screenshot.

## Gotchas

- Not driven yet. Fix the scroll count in this file after the first run.
- Back from the app goes to the watchface, not to the launcher.
