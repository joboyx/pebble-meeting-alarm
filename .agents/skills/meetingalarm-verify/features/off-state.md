# Off state

Added in v1.1.0. The "Meeting alarms" switch in the settings page turns every alarm off. After the save, the watch cancels every planned alarm and every sync wakeup, so nothing rings and no sync pop-ups show. Opening Meeting Alarm on the watch shows the off screen instead of the list: after v1.2.0 a slashed bell, "Alarms are off", "Turn them on in the Pebble app settings" and the hint "Hold Down: vibrations" (up to v1.2.0 the text "Meeting alarms are off. Turn them on in the Pebble app."). A save with the switch on starts a sync, which brings the plan back.

## Sub-features

- `off-screen` with alarms off, the app shows the slashed bell, "Alarms are off", "Turn them on in the Pebble app settings" and "Hold Down: vibrations".
- `off-no-wakeups` with alarms off, no meeting alarm rings and no sync pop-up shows.
- `off-back-on` switch on and save: the watch syncs and the main list comes back.

## How to get to it (user POV)

- Pebble app → Meeting Alarm → gear → **Settings** → turn "Meeting alarms" off → **Save**. Then open Meeting Alarm on the watch.

## Driving it with emu

Preconditions:

- Emulator: baseline from [README.md](./README.md) with the phone side up.
- Watch: v1.1.0 or later on the watch, `pebble logs --phone <phone-ip>` running, and a meeting in the phone calendar within the next hour.

- **Emulator: off and back on.** Use the settings recipe ([../SKILL.md](../SKILL.md) step 5, "Settings page on the emulator"): click the "Meeting alarms" switch, press **Save**, then `$H wait 'Sync: alarms off' 30`. The log has `pkjs> Meeting Alarm: settings saved`, `pkjs> Meeting Alarm: alarms off`, `Sync: settings on 0, …` and `Sync: alarms off; every wakeup cancelled`. `$H shot off` shows "Alarms are off" and "Turn them on in the Pebble app settings" (a 2026-12-12 run showed both, the help text on two lines). Open the page again, switch on, **Save**, `$H wait 'Sync: committed' 60`: the list and the footer are back. This proves `off-screen` and `off-back-on` on the emulator.
- **Emulator: no wakeups.** Not proven on the emulator: wakeup launches do not reproduce there ([meeting-alarm.md](./meeting-alarm.md)). `off-no-wakeups` stays `watch only`.
- **Off.** The operator turns the switch off and saves. On the watch, open Meeting Alarm: the off screen shows both lines. Ask the operator to read them back.
- **No wakeups.** Leave alarms off past the meeting time and past the next sync time the footer showed before. Ask the operator: no ring and no pop-up. The watch log has no sync from a wakeup in that time.
- **Back on.** Turn the switch on and save. Open Meeting Alarm: the list and the footer "✓ Synced <time>" are back.
- **Proof.** The operator's answers in `$EV/operator.txt` and the watch log for the time window.

## Gotchas

- Opening the app by hand while alarms are off is a user launch, not a sync pop-up. Count only wakeup launches in `off-no-wakeups`.
