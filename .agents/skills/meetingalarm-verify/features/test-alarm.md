# Test alarm

A long press of Select on the main screen fires a test alarm. It looks and rings like a real alarm: an orange screen with the title "Test alarm", "Starts HH:MM" (now + 1 minute) and "Any button: dismiss". Any button dismisses it and returns to the main screen. With no button, the ring stops after 2 minutes and the hint reads "Missed? Any button: close".

## Sub-features

- `test-ring` Select long press shows the alarm screen and starts the ring (repeating vibration, backlight on).
- `test-dismiss` Back, Up, Select or Down dismisses it and shows the main screen again.
- `test-limit` after 2 minutes with no button, the ring stops and the hint reads "Missed? Any button: close".
- `test-touch` a touch on the screen does not dismiss.

## How to get to it (user POV)

- Open Meeting Alarm, then press and hold Select.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). The main screen is on top.

- **Ring.** Run `$H press select 1000`, then `$H shot test-alarm`. The screen is orange, with "Test alarm", "Starts HH:MM" and "Any button: dismiss".
- **Dismiss.** Run `$H press down` (or `up`, `select`, `back`), then `$H shot after-dismiss`. The main screen with "Meeting alarms" is back.
- **Limit.** Ring again with `$H press select 1000`. Take no action for 125 s, then run `$H shot test-limit`. The hint reads "Missed? Any button: close". Then `$H press down` closes it.
- **Vibration, backlight, touch.** `watch only`: the emulator shows no vibration, and the helper has no touch input.
- **Proof.** One screenshot per state with its `steps.log` lines.

## Gotchas

- `$H press select` with the default 100 ms is a short press. It does not fire the test alarm.
- Back dismisses like the other buttons. It does not leave the app while the alarm rings.
