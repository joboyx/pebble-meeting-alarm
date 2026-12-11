# Meeting alarm

One minute before each planned meeting, a wakeup opens the app and rings: the orange alarm screen with the meeting title, "Starts HH:MM" and "Any button: dismiss". A button dismisses the alarm, and the app closes after its sync. A missed ring shows "Missed? Any button: close".

## Sub-features

- `alarm-wakeup` the watch wakes the app at the meeting start minus 60 s and rings.
- `alarm-dismiss` a button dismisses, then the app exits within 10 s or when its sync ends.
- `alarm-merged` meetings that start in the same minute ring once, titled `<first title> +N`.

## How to get to it (user POV)

- Have a meeting in a phone calendar that the Calendar plugin reads, and open the app once so it syncs. Wait for the meeting.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md).

- **Wakeup.** Not reproduced on the emulator (see the gotchas). Report `watch only`. On the watch: add a meeting 5 minutes ahead, open the app, and check that the list shows it. Then wait, and ask the operator whether the watch rang at the start minus 1 minute.
- **Dismiss.** On the watch, the operator presses a button. The app closes within about 10 s.
- **Merged title.** Covered by the planner unit tests (`npm test`). On the watch: two meetings in the same minute show one row `<title> +1`.
- **Proof.** `pebble logs --phone <ip>` output and the operator's answers in `$EV/operator.txt`.

## Gotchas

- On the emulator, a forward `emu-set-time` to just before a wakeup did not fire it. A later clock change showed "While your Pebble was off wakeup events occurred for: Meeting Alarm" and launched the app for the missed alarm. That is the missed-wakeup path, not the on-time ring.
- The alarm path writes no log line. Prove it with the screen.
