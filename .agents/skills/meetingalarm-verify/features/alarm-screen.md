# Alarm screen

Added after v1.2.0. The alarm screen (meeting alarm, snooze ring, test alarm) has a clock on top, a bell in pulsing rings, the meeting start as a large LECO time, a line with the time to the start, and the title. An action bar on the right shows zz on Up while Up snoozes, and ✕ on Select and Down; Back also dismisses, and touch does nothing. Before the meeting start the fill is coral (ALARM_SOON) with black text; at the start (a 0 min lead, a snooze ring, or a ring that runs past the start) it turns red-pink (ALARM_NOW) with white text and "starting now". A snooze shows a navy "Snoozed" screen with the ring-again time for 1.5 s before the app moves on. A ring that reaches its limit with no button shows the grey "Missed" screen. Colours come from `src/c/theme.h`. The button rules are in [snooze.md](./snooze.md) and [test-alarm.md](./test-alarm.md).

## Sub-features

- `alarm-look-soon` ringing before the start: coral fill, black text, "starts in <n> min" (minutes round up), zz on Up when a snooze is offered.
- `alarm-look-now` ringing at or after the start: red-pink fill, white text, "starting now" (then "started <n> min ago"), no zz.
- `alarm-action-bar` the zz shows only while Up snoozes; with a refused snooze it goes away and "Can't snooze: another alarm is due" replaces the time line.
- `alarm-pulse` the two rings round the bell breathe while the alarm rings, and stop with the ring.
- `alarm-snoozed` Up that snoozes: the navy screen with a zz badge, "Snoozed", "rings again at", the time and the title, for 1.5 s; any button ends it sooner. Then the same exit as a dismiss (main screen after a user launch; the app exits after a wakeup launch and its sync).
- `alarm-missed` the ring limit with no button: the grey screen with a slashed bell, "Missed", the title, "started <time>" and "Any button: close".
- `alarm-test-line` the test alarm shows "<pattern> · up to <limit>" under its title.

## How to get to it (user POV)

- Let a meeting alarm ring, or hold Select on the main screen for a test alarm.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). The main screen is on top.

- **Before the start.** `$H press select 1000`, `$H wait 'Test alarm' 10`, `$H shot alarm-soon`: coral fill, the clock, the bell, the start time (now + 1 min), "starts in 1 min", "Test alarm", "<pattern> · up to <limit>", zz on Up and ✕ on Select and Down.
- **Snoozed.** Within 30 s of the ring, `$H press up` and at once `$H shot snoozed`: the navy "Snoozed" screen with the ring-again time. `$H wait 'Snooze' 5` shows `Snooze wakeup <id> at <t>`. Read the main screen before the next press.
- **At the start.** Leave the app open on the main screen until `<t>`: the snooze ring shows the red-pink look with white text, "starting now" and no zz. Take `$H shot alarm-now` after `<t>`.
- **Refused.** While the snooze is pending, ring a second test alarm and press Up: "Can't snooze: another alarm is due" in place of the time line, and no zz ([snooze.md](./snooze.md)).
- **Missed.** Let a ring run for the ring limit plus 5 s with no button, then `$H shot missed`: the grey "Missed" screen. `$H press down` closes it.
- **Pulse.** Two screenshots a moment apart while it rings show the rings at different sizes. The motion itself is `watch only`.
- **Proof.** One screenshot per look with its `steps.log` lines. A 2026-12-12 run proved all seven sub-features but the pulse motion on the emulator.

## Gotchas

- The meeting-alarm path (a wakeup launch) does not run on the emulator ([meeting-alarm.md](./meeting-alarm.md)); the test alarm and its snooze ring show the same looks.
- The snooze confirmation holds 1.5 s: a press in that time closes it instead of doing what it does on the next screen.
- White on red-pink is about 3.9:1, enough only for the large text on that screen; check new small text there by eye.
