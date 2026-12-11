# Test alarm

A long press of Select on the main screen fires a test alarm. It looks and rings like a real alarm for a meeting that starts in 1 minute ([alarm-screen.md](./alarm-screen.md)): after v1.2.0 a dark screen with a blue ring round the bell, the start time (now + 1 min), "starts in 1 min", the title "Test alarm", the line "<pattern> · up to <limit>", and an action bar with zz on Up (no zz with Snooze off) and ✕ on Select and Down. Up snoozes it to now + 1 minute; the other buttons dismiss it and return to the main screen. With no button, the ring stops at the limit and the "Missed" screen shows. Up to v1.2.0 it was an orange screen with "Vibration: <pattern> · up to <limit>" and the hints "Up: snooze to <t>" / "Other buttons: dismiss", and "Missed? Any button: close". In v1.0.0 the second line is "Starts HH:MM" (now + 1 minute), the limit is 2 minutes and any button dismisses. Added in v1.1.0: the line names the saved vibration and ring limit, the ring uses the saved vibration, limit, pause and backlight, Up snoozes, and **Save and test on watch** in the settings page fires the same test alarm from the phone.

## Sub-features

- `test-ring` Select long press shows the alarm screen and starts the ring (repeating vibration; backlight on unless "Flash backlight" is off).
- `test-dismiss` Back, Select or Down dismisses it and shows the main screen again. Up snoozes it to now + 1 minute (`test-snooze`); with Snooze off, Up dismisses too.
- `test-snooze` Up stops the ring, logs `Snooze wakeup <id> at <t>`, shows the "Snoozed" screen for 1.5 s, then the main screen again (the app was opened by the user). At `<t>` the test alarm rings again in the at-start look, "starting now", with no zz. Up while another snooze is still pending shows "Can't snooze: another alarm is due" and the ring goes on ([snooze.md](./snooze.md)).
- `test-limit` after the ring limit (2 minutes by default) with no button, the ring stops and the "Missed" screen shows "Any button: close".
- `test-touch` a touch on the screen does not dismiss.
- `test-settings-line` added in v1.1.0: the line names the saved vibration and ring limit ("30 s", or whole minutes as "1 min"); with no saved settings, "Reveille · up to 2 min" ("Vibration: Reveille · up to 2 min" up to v1.2.0).
- `test-from-phone` added in v1.1.0: **Save and test on watch** rings the test alarm on the watch with the choices just saved ([settings-page.md](./settings-page.md)).

## How to get to it (user POV)

- Open Meeting Alarm, then press and hold Select.
- Added in v1.1.0: Pebble app → Meeting Alarm → gear → **Settings** → **Save and test on watch**.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). The main screen is on top.

- **Ring.** Run `$H press select 1000`, `$H wait 'Test alarm' 10`, then `$H shot test-alarm`. The screen is black with a blue ring round the bell, the start time, "starts in 1 min", "Test alarm", "<pattern> · up to <limit>", and zz on Up. A 2026-12-12 run with Pulse and 1 min saved showed "12:38 AM", "starts in 1 min" and "Pulse · up to 1 min" (12 h clock).
- **zz goes at 30 s.** Leave a ring alone for more than 30 s (ring limit over 30 s), then `$H shot test-no-zz`: the Up slot is blank and Up dismisses ([snooze.md](./snooze.md)).
- **Dismiss.** Run `$H press down` (or `select`, `back`), then `$H shot after-dismiss`. The main screen with its list is back.
- **Snooze.** Ring again, then within 30 s run `$H press up`, at once `$H shot snoozed` (the "Snoozed" screen), then `$H wait 'Snooze' 10`: the log has `Snooze wakeup <id> at <t>`, and `$H shot after-snooze` shows the main screen. Take `$H shot snooze-rings` after `<t>` (unix seconds): "Test alarm" in the at-start look, "starting now", no zz. The snooze wakeup fires on the emulator when the app stays open and the clock runs in real time.
- **Second snooze refused.** Before `<t>`, ring a second test alarm and press Up: `$H wait 'Snooze' 10` shows `Snooze at <t2> refused: a snooze is pending, or another wakeup is within 60 s`, and the screen reads "Can't snooze: another alarm is due" and keeps ringing. `$H press down` dismisses it. The first snooze still rings at `<t>` with the title "Test alarm".
- **Limit.** Ring again with `$H press select 1000`. Take no action for the ring limit plus 5 s, then run `$H shot test-limit`. The "Missed" screen shows, with "Any button: close". Then `$H press down` closes it.
- **From the page.** Open the settings page with the emulator recipe ([../SKILL.md](../SKILL.md) step 5), pick Pulse and 1 min, and press **Save and test on watch**. The log has `pkjs> Meeting Alarm: settings saved, test alarm asked`, `Sync: settings on 1, pattern 1, ring 60 s, …` and `Test alarm`; the screen names Pulse and 1 min.
- **Vibration, backlight, touch.** `watch only`: the emulator shows no vibration, and the helper has no touch input.
- **Proof.** One screenshot per state with its `steps.log` lines; for the watch steps, the operator's answers in `$EV/operator.txt`.

## Gotchas

- `$H press select` with the default 100 ms is a short press. It does not fire the test alarm.
- Back dismisses like the other buttons. It does not leave the app while the alarm rings.
- Up more than 30 s after the test alarm started: the meeting start (now + 1 min) is too close, so Up dismisses.
- The "Snoozed" screen holds 1.5 s, then the main screen shows (a user launch). A press in that time closes it and does nothing else: a `press select 1000` there fires no second test alarm.
