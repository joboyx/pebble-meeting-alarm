# Snooze

Added in v1.1.0. With Snooze on (the default), Up on a ringing alarm stops the ring and rings the alarm again at the meeting start, the lead time later: an alarm at 9:29 rings again at 9:30. The other buttons dismiss. After v1.2.0 the action bar shows zz on Up while Up snoozes, and a snooze shows the "Snoozed" screen with the ring-again time for 1.5 s ([alarm-screen.md](./alarm-screen.md)); up to v1.2.0 the hint read "Up: snooze to <time>" / "Other buttons: dismiss". The watch keeps one snoozed alarm. The snooze is refused while another snooze is still pending, or when another wakeup (an alarm still ahead, or the refresh) is within 60 s of the snooze time: the screen reads "Can't snooze: another alarm is due" and keeps ringing until a button dismisses it. With a 0 min lead, on the snoozed alarm itself, or when the meeting starts within 30 s, Up shows no zz and dismisses like the other buttons. The 30 s rule also runs while the alarm rings: 30 s before the start the zz goes away and Up dismisses. The snooze has its own wakeup slot: a plan holds at most 6 alarms, 1 snooze and 1 refresh.

## Sub-features

- `snooze-up` Up on a ringing alarm stops the ring and logs `Snooze wakeup <id> at <t>`; the "Snoozed" screen shows; the alarm rings again at the meeting start in the at-start look with no zz.
- `snooze-refused` with another wakeup within 60 s of the meeting start, Up shows "Can't snooze: another alarm is due" and the ring goes on.
- `snooze-second-refused` while a snooze is still pending, Up on another alarm shows "Can't snooze: another alarm is due" and the ring goes on; the pending snooze keeps its alarm and time.
- `snooze-late` a ring held to 30 s before the meeting start loses its zz; Up then dismisses.
- `snooze-off` with Snooze off in the settings page, Up shows no zz and dismisses.
- `snooze-zero-lead` with "Ring before the meeting" at 0 min, Up dismisses.
- `snooze-over-end` an end reminder within 60 s of the meeting start does not refuse the snooze: it leaves the plan ([end-reminder.md](./end-reminder.md)).
- `snooze-slots` a plan never uses more than 8 wakeups: 6 alarms, 1 snooze, 1 refresh.

## How to get to it (user POV)

- Have a meeting in a phone calendar, let its alarm ring, and press Up.
- Fire a test alarm (Select long press) and press Up within 30 s: it rings again 1 minute after it started.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md) for the emulator part. For the watch part: v1.1.0 or later on the watch and `pebble logs --phone <phone-ip>` running.

- **Emulator: hint and snooze.** A meeting alarm needs a wakeup launch, which the emulator does not reproduce ([meeting-alarm.md](./meeting-alarm.md)). The test alarm is an alarm for a meeting 1 minute ahead, so it is the emulator path for `snooze-up` and `snooze-second-refused`: run **Snooze** and **Second snooze refused** in [test-alarm.md](./test-alarm.md). Expect zz on Up, the "Snoozed" screen after Up, the log `Snooze wakeup <id> at <t>`, then at `<t>` "Test alarm" in the at-start look with no zz. A second test alarm with Up before `<t>` logs `Snooze at <t2> refused: a snooze is pending, or another wakeup is within 60 s`, shows "Can't snooze: another alarm is due" and drops the zz (proved 2026-12-12).
- **Emulator: zz goes at 30 s.** With a ring limit over 30 s, fire a test alarm (`$H press select 1000`, `$H wait 'Test alarm' 10`) and press nothing for more than 30 s, then `$H shot snooze-late`: the Up slot of the action bar is blank (proved 2026-12-12: zz gone at start minus 27 s). The host C test `test_snooze_offered` proves the same 30 s rule that the snooze check uses.
- **Emulator: refused near an alarm.** Set the clock 2 minutes before a planned alarm of the emulator sample data (`$H set-time HH:MM:SS`), fire a test alarm and press Up: its snooze time is within 60 s of the alarm, so the screen reads "Can't snooze: another alarm is due".
- **Emulator: Snooze off.** Turn Snooze off with the settings recipe ([../SKILL.md](../SKILL.md) step 5) and fire a test alarm: Up shows no zz and dismisses.
- **Slot rule and refusals.** The host C tests (`npm run test:c`) cover the slot rule (6 + 1 + 1, never more than 8), the refusal of a snooze within 60 s of another wakeup, and the refusal while a snooze is pending. They prove the rule, not the screen.
- **Snooze (watch).** Settings: lead 2 min, Snooze on. Add a meeting 5 minutes ahead and save, so the watch syncs. When it rings (start minus 2 min), the operator checks the zz on Up, then presses Up: the ring stops, the "Snoozed" screen shows "rings again at <start>" for about 1.5 s, and the app exits after its sync. At the meeting start it rings again in the at-start look with no zz. Ask both answers, one at a time.
- **Refused (watch).** Lead 1 min. Two meetings: one at T, one at T + 1 min (their alarms are T − 1 min and T, 60 s apart). At the first alarm, Up: the screen reads "Can't snooze: another alarm is due" and keeps ringing. Then any other button dismisses.
- **Snooze off, zero lead (watch).** Turn Snooze off (or set the lead to 0 min), save, and let a meeting ring: Up dismisses.
- **Proof.** Emulator: screenshots and log lines in `$EV`. Watch: the operator's answers in `$EV/operator.txt` with the times, and the watch log.

## Gotchas

- A snooze rings at the meeting start, not a fixed number of minutes later. With a 1 min lead the snooze is 1 minute.
- On the emulator the two test-alarm snoozes are always within 60 s of each other, so the Wakeup API would refuse the second one too. The log line tells the paths apart: `refused: a snooze is pending, or …` is the app's own check; `Snooze at <t> refused: <code>` is the Wakeup API.
- A snooze ring is used up when it rings: it cannot be snoozed again.
