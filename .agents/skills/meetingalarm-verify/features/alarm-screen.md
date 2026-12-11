# Alarm screen

Added after v1.2.0. The alarm screen (meeting alarm, snooze ring, test alarm) has a clock on top, a bell in pulsing rings, the meeting start as a large LECO time, a line with the time to the start, and the title. A navy action bar on the right shows a white zz on Up while Up snoozes (until 30 s before the meeting start), and a white ✕ on Select and Down; Back also dismisses, and touch does nothing. Every look is house dark: black background, white time and title. Before the meeting start the rings round the bell and the "starts in" line are blue (ACCENT); at the start (a 0 min lead, a snooze ring, or a ring that runs past the start) they turn pink-red (ALARM_NOW) with "starting now". A snooze shows a navy "Snoozed" screen with the ring-again time for 1.5 s before the app moves on. A ring that reaches its limit with no button shows the dark "Missed" screen with "Missed" in orange (WARN). Colours come from `src/c/theme.h`. The button rules are in [snooze.md](./snooze.md) and [test-alarm.md](./test-alarm.md).

## Sub-features

- `alarm-look-soon` ringing before the start: black background, blue rings, white time and title, "starts in <n> min" in blue (minutes round up), zz on Up when a snooze is offered.
- `alarm-look-now` ringing at or after the start: black background, pink-red rings, "starting now" in pink-red (then "started <n> min ago"), no zz.
- `alarm-action-bar` the zz shows only while Up snoozes: it goes away 30 s before the meeting start (Up then dismisses), and with a refused snooze, where "Can't snooze: another alarm is due" in orange replaces the time line.
- `alarm-pulse` the two rings round the bell breathe while the alarm rings, and stop with the ring.
- `alarm-snoozed` Up that snoozes: the navy screen with a zz badge, "Snoozed", "rings again at", the time and the title, for 1.5 s; any button ends it sooner. Then the same exit as a dismiss (main screen after a user launch; the app exits after a wakeup launch and its sync).
- `alarm-missed` the ring limit with no button: the black screen with a slashed bell on a navy disc, "Missed" in orange, the title, "started <time>" and "Any button: close".
- `alarm-test-line` the test alarm shows "<pattern> · up to <limit>" under its title.

## How to get to it (user POV)

- Let a meeting alarm ring, or hold Select on the main screen for a test alarm.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). The main screen is on top.

- **Before the start.** `$H press select 1000`, `$H wait 'Test alarm' 10`, `$H shot alarm-soon`: black background, the clock, the bell in blue rings, the start time (now + 1 min), "starts in 1 min" in blue, "Test alarm", "<pattern> · up to <limit>", zz on Up and ✕ on Select and Down.
- **zz goes at 30 s.** Leave that ring alone for more than 30 s (the ring limit must be longer than 30 s), then `$H shot alarm-no-zz`: the same look with the Up slot blank. Up now dismisses. A 2026-12-12 run: test alarm at 00:37:59 (start 00:38:59), zz gone at 00:38:32.
- **Snoozed.** Within 30 s of the ring, `$H press up` and at once `$H shot snoozed`: the navy "Snoozed" screen with the ring-again time. `$H wait 'Snooze' 5` shows `Snooze wakeup <id> at <t>`. Read the main screen before the next press.
- **At the start.** Leave the app open on the main screen until `<t>`: the snooze ring shows pink-red rings and "starting now" on black, and no zz. Take `$H shot alarm-now` after `<t>`.
- **Refused.** While the snooze is pending, ring a second test alarm and press Up: "Can't snooze: another alarm is due" in orange in place of the time line, and no zz ([snooze.md](./snooze.md)).
- **Missed.** Let a ring run for the ring limit plus 5 s with no button, then `$H shot missed`: the dark "Missed" screen with "Missed" in orange. `$H press down` closes it.
- **Pulse.** Two screenshots a moment apart while it rings show the rings at different sizes. The motion itself is `watch only`.
- **Proof.** One screenshot per look with its `steps.log` lines. A 2026-12-12 run proved all seven sub-features but the pulse motion on the emulator.

## Gotchas

- The meeting-alarm path (a wakeup launch) does not run on the emulator ([meeting-alarm.md](./meeting-alarm.md)); the test alarm and its snooze ring show the same looks.
- The snooze confirmation holds 1.5 s: a press in that time closes it instead of doing what it does on the next screen.
- The alarm colours are accents on black (blue 8.5:1, pink-red 5.4:1, orange 11:1), never fills; keep new text white or dim grey.
- With a ring limit of 30 s or less, the ring ends before the zz goes: set a longer limit for the **zz goes at 30 s** step.
