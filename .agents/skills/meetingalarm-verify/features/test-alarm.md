# Test alarm

A long press of Select on the main screen fires a test alarm. It looks and rings like a real alarm for a meeting that starts in 1 minute: an orange screen with the title "Test alarm", the line "Vibration: <pattern> · up to <limit>", and the hint "Up: snooze to <now + 1 min>" / "Other buttons: dismiss" ("Any button: dismiss" with Snooze off). Up snoozes it to now + 1 minute; the other buttons dismiss it and return to the main screen. With no button, the ring stops at the limit and the hint reads "Missed? Any button: close". In v1.0.0 the second line is "Starts HH:MM" (now + 1 minute), the limit is 2 minutes and any button dismisses. Added in v1.1.0: the line names the saved vibration and ring limit, the ring uses the saved vibration, limit, pause and backlight, Up snoozes, and **Save and test on watch** in the settings page fires the same test alarm from the phone.

## Sub-features

- `test-ring` Select long press shows the alarm screen and starts the ring (repeating vibration; backlight on unless "Flash backlight" is off).
- `test-dismiss` Back, Select or Down dismisses it and shows the main screen again. Up snoozes it to now + 1 minute (`test-snooze`); with Snooze off, Up dismisses too.
- `test-snooze` Up stops the ring, logs `Snooze wakeup <id> at <t>` and shows the main screen again (the app was opened by the user). At `<t>` the test alarm rings again with "Any button: dismiss". Up while another snooze is still pending shows "Can't snooze: another alarm is due" and the ring goes on ([snooze.md](./snooze.md)).
- `test-limit` after the ring limit (2 minutes by default) with no button, the ring stops and the hint reads "Missed? Any button: close".
- `test-touch` a touch on the screen does not dismiss.
- `test-settings-line` added in v1.1.0: the line names the saved vibration and ring limit ("30 s", or whole minutes as "1 min"); with no saved settings, "Vibration: Reveille · up to 2 min".
- `test-from-phone` added in v1.1.0: **Save and test on watch** rings the test alarm on the watch with the choices just saved ([settings-page.md](./settings-page.md)).

## How to get to it (user POV)

- Open Meeting Alarm, then press and hold Select.
- Added in v1.1.0: Pebble app → Meeting Alarm → gear → **Settings** → **Save and test on watch**.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). The main screen is on top.

- **Ring.** Run `$H press select 1000`, `$H wait 'Test alarm' 10`, then `$H shot test-alarm`. The screen is orange, with "Test alarm", "Vibration: <pattern> · up to <limit>" and "Up: snooze to <t>" / "Other buttons: dismiss". A v1.1.0 run with Pulse and 1 min saved showed "Vibration: Pulse · up to 1 min" and "Up: snooze to 9:48 PM" (12 h clock).
- **Dismiss.** Run `$H press down` (or `select`, `back`), then `$H shot after-dismiss`. The main screen with "Meeting alarms" is back.
- **Snooze.** Ring again, then within 30 s run `$H press up` and `$H wait 'Snooze' 10`: the log has `Snooze wakeup <id> at <t>`, and `$H shot after-snooze` shows the main screen. Take `$H shot snooze-rings` after `<t>` (unix seconds): "Test alarm" with "Any button: dismiss". The snooze wakeup fires on the emulator when the app stays open and the clock runs in real time.
- **Second snooze refused.** Before `<t>`, ring a second test alarm and press Up: `$H wait 'Snooze' 10` shows `Snooze at <t2> refused: a snooze is pending, or another wakeup is within 60 s`, and the screen reads "Can't snooze: another alarm is due" and keeps ringing. `$H press down` dismisses it. The first snooze still rings at `<t>` with the title "Test alarm".
- **Limit.** Ring again with `$H press select 1000`. Take no action for the ring limit plus 5 s, then run `$H shot test-limit`. The hint reads "Missed? Any button: close". Then `$H press down` closes it.
- **From the page.** Open the settings page with the emulator recipe ([../SKILL.md](../SKILL.md) step 5), pick Pulse and 1 min, and press **Save and test on watch**. The log has `pkjs> Meeting Alarm: settings saved, test alarm asked`, `Sync: settings on 1, pattern 1, ring 60 s, …` and `Test alarm`; the screen names Pulse and 1 min.
- **Vibration, backlight, touch.** `watch only`: the emulator shows no vibration, and the helper has no touch input.
- **Proof.** One screenshot per state with its `steps.log` lines; for the watch steps, the operator's answers in `$EV/operator.txt`.

## Gotchas

- `$H press select` with the default 100 ms is a short press. It does not fire the test alarm.
- Back dismisses like the other buttons. It does not leave the app while the alarm rings.
- Up more than 30 s after the test alarm started: the meeting start (now + 1 min) is too close, so Up dismisses.
- "Snoozed to <t>" shows only on an alarm from a wakeup launch, until the app exits (at once, or when the sync ends). On a test alarm the app was opened by the user, so the alarm screen closes at once and the main screen shows.
