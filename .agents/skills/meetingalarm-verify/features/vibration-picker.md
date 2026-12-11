# Vibration picker

Added in v1.2.0. A long press of Down on the main screen (also on the off screen) opens the "Vibrations" screen: the five patterns in id order (Reveille, Pulse, Jackhammer, Heartbeat, Nudge), the one in use marked (after v1.2.0 a check before the name; before, the subtitle "In use"), and the hint "Select: feel · Hold Select: use". After v1.2.0 each row also shows the length of one round ("15.1 s") and a rhythm bar drawn from the pattern's on/off table, under a status bar clock. Select plays one round of the selected pattern on the watch. A long press of Select sends the pattern to the phone. Only after the phone ACKs does the watch use it: the mark moves and the screen shows "Using <name>". With no phone, the screen shows "Not saved: phone not connected" and the old pattern stays. The settings page opens with the picked pattern next time.

## Sub-features

- `vibes-open` a long press of Down on the main screen or the off screen opens the Vibrations screen, the pattern in use selected and checked.
- `vibes-rhythm` each row shows the round length and a bar with one block per "on" step, scaled to the row (Pulse: four even blocks; Jackhammer: twelve).
- `vibes-preview` Select plays one round of the selected pattern at once: no alarm screen, no repeat, no pause. A second Select replaces a preview that still plays. Back stops it.
- `vibes-pick` a long press of Select: the phone saves the pattern, the watch stores it, the check moves and the screen shows "Using <name>"; while the phone answers, the row shows "Saving…" in place of its length. The next test alarm and meeting alarm ring with it.
- `vibes-pick-failed` with no phone, a long press of Select shows "Not saved: phone not connected" and the mark stays.
- `vibes-page` the settings page opens with the picked pattern selected, and says "Feel each pattern on the watch: hold Down in Meeting Alarm." under the Vibration picker.

## How to get to it (user POV)

- Open Meeting Alarm, then press and hold Down.
- In the settings page, the line under the Vibration picker points there.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). The main screen is on top.

- **Open.** `$H press down 1000`, then `$H shot vibes`. The header reads "Vibrations" and "Select: feel · Hold Select: use"; the saved pattern is selected and checked. A 2026-12-12 run with Pulse saved showed Reveille 15.1 s, Pulse (checked) 3.5 s, Jackhammer 1.4 s and Heartbeat 1.5 s, each with its rhythm bar.
- **Preview.** Move to a row with `$H press down` or `$H press up`, then `$H press select` and `$H wait 'Vibe preview' 10`: the log has `Vibe preview: pattern <n>, <steps> steps, <ms> ms` (Jackhammer: `pattern 2, 23 steps, 1400 ms`). No alarm screen shows.
- **Pick.** `$H press select 1000`, then `$H wait 'Pattern pick' 15`: the watch log has `Pattern pick <n>: phone ACK, stored` and the phone log `pkjs> Meeting Alarm: pattern picked <n>`. `$H shot vibes-picked`: the picked row has the check, the old row has none, and the footer reads "Using <name>".
- **Page.** Open the settings page with the emulator recipe ([../SKILL.md](../SKILL.md) step 5). The Vibration chip of the picked pattern is pressed, and the line "Feel each pattern on the watch: hold Down in Meeting Alarm." shows under the drawn round. Read the chip in the browser: `$AB eval "document.querySelector('[data-k=pattern] [aria-pressed=true]').textContent"`.
- **Pick with no phone.** `$H phone-off`, then open the screen and press `select 1000` on another row. `$H shot vibes-not-saved`: the footer reads "Not saved: phone not connected" and the mark did not move. The watch log line `Pattern pick <n> not saved: <reason>` is not in `logs.txt`: `press` stops the QEMU log stream (one client).
- **Pick during a sync.** A pick that the phone saves while a sync runs queues a second sync, so the watch ends on the picked pattern. Drive it by opening the screen right after `$H up` and picking before `Sync: committed` shows: the phone log then shows a second sync, and the next `Sync: settings on …` line carries the picked `pattern <n>`.
- **Off screen.** With alarms off (the [off-state.md](./off-state.md) recipe), `$H press down 1000` opens the same screen.
- **Vibration feel.** `watch only`: the emulator has no vibration motor. Ask the operator: Select on each row gives one round of that pattern, and Back during a long pattern (Reveille, 15 s) stops it.
- **Proof.** The screenshots with their `steps.log` lines, the `Vibe preview` and `Pattern pick` lines, the phone's `pattern picked` line; for the feel, the operator's answers in `$EV/operator.txt`.

## Gotchas

- A pick changes the setting that the emulator's phone side keeps across runs. Pick the earlier pattern again before `$H down`, to leave it as found.
- A short `$H press down` scrolls the list; only `$H press down 1000` opens the screen.
- The list scrolls when the footer shows, so the header can scroll out of view after a pick.
