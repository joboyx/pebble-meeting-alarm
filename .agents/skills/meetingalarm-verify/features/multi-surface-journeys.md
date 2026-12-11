# Multi-surface journeys

Paths that cross the phone side, the watch app and the watch system screens. A full sweep ends here.

## Sub-features

- `journey-first-run` install, sync from the phone, the alarm list, a test alarm, dismiss, exit to the watchface.
- `journey-real-day` on the watch: a real meeting rings 1 minute before it starts, is dismissed, and the glance moves to the next meeting.

## How to get to it (user POV)

- Install the app and open it, then use it through a working day.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md), before `$H up`.

- **First run.** Run `$H up`, then `$H wait 'Sync: committed' 60`, then `$H shot j-main`, `$H press select 1000`, `$H shot j-alarm`, `$H press down`, `$H shot j-main-again`, `$H press back`, `$H shot j-watchface`. The screens in order: the list (emulator sample data), the dark "Test alarm" screen with its blue ring and action bar, the list again, the watchface.
- **Real day.** `watch only`: the steps in [meeting-alarm.md](./meeting-alarm.md) and [launcher-glance.md](./launcher-glance.md) on the watch, with the operator's answers in `$EV/operator.txt`.
- **Proof.** The screenshots in order, with the `steps.log` lines between them.

## Gotchas

- Run `$H down` at the end of the journey, also after a failure.
