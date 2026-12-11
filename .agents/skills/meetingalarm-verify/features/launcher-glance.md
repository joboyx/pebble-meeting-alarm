# Launcher glance

In the watch launcher, the Meeting Alarm entry shows the next alarm as "Next <when> <title>". After the last alarm, or with an empty plan, it shows "No meetings". A commit writes the glance.

## Sub-features

- `glance-next` "Next <when> <title>" for the next planned alarm, then the following one after it passes.
- `glance-empty` "No meetings" when no alarm is left.

## How to get to it (user POV)

- From the watchface, press Select to open the launcher, then scroll with Up and Down to Meeting Alarm.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md), with a `Sync: committed` line.

- **Open the launcher.** Run `$H press back` (to the watchface), `$H press select`, then `$H shot launcher`. Scroll with `$H press down` and `$H shot launcher-<n>` until the Meeting Alarm entry is selected.
- **Next alarm.** The selected entry shows "Next <when> <title>" with the first row of the main screen (emulator sample data).
- **Proof.** The launcher screenshot next to the main-screen screenshot.

## Gotchas

- Not driven yet. Fix the scroll count in this file after the first run.
- Back from the app goes to the watchface, not to the launcher.
