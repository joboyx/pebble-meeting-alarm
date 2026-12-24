<p align="center">
  <img src="docs/store/icon-large-144.png" alt="Meeting Alarm icon: a calendar page with one blue meeting square and blue alarm waves on both sides, on a dark rounded square." width="128">
</p>

<h1 align="center">Meeting Alarm</h1>

<p align="center">A watchapp for Pebble Time 2 and Pebble Round 2 that rings like an alarm one minute before each meeting in your phone calendar.</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="License: MIT"></a>
  <a href="https://developer.repebble.com/"><img src="https://img.shields.io/badge/Pebble%20Time%202%20%7C%20Round%202-watchapp-ff4700.svg" alt="Pebble Time 2 and Pebble Round 2 watchapp"></a>
  <a href="https://github.com/joboyx/pebble-meeting-alarm/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/joboyx/pebble-meeting-alarm/ci.yml?branch=main" alt="CI status"></a>
  <a href="https://github.com/joboyx/pebble-meeting-alarm/releases/latest"><img src="https://img.shields.io/github/v/release/joboyx/pebble-meeting-alarm" alt="Latest release"></a>
</p>

<p align="center">
  <img src="docs/store/emery_1-main.png" alt="Main screen under the clock and the TODAY header: Design review at 1:00 AM, in 43 min, alarm 12:59, highlighted; Lunch with Sam at 3:00 AM, in 2 h 43; the footer Synced 12:17 AM." width="200">
  <img src="docs/store/emery_2-alarm.png" alt="Dark alarm screen: a bell in a blue ring, the start time 12:47 AM, starts in 1 min, Test alarm, Pulse up to 1 min, and an action bar with zZ on Up and a cross on Select and Down." width="200">
  <img src="docs/store/emery_3-vibrations.png" alt="Vibrations screen: Reveille, Pulse (checked, in use), Jackhammer and Heartbeat, each with the length of one round and a bar of its rhythm." width="200">
</p>

<p align="center">
  <img src="docs/store/gabbro_1-main.png" alt="The same list on the round Pebble Round 2: Design review at 00:00, in 1 h 00, alarm 23:59, highlighted in the middle; Lunch with Sam at 02:00 below it; Synced 23:00 at the bottom." width="200">
  <img src="docs/store/gabbro_2-alarm.png" alt="The alarm on the Pebble Round 2: a bell in a blue ring, 23:04, starts in 1 min, Test alarm, and a curved action bar with zZ and two crosses." width="200">
  <img src="docs/store/gabbro_3-vibrations.png" alt="The Vibrations screen on the Pebble Round 2, with Pulse checked and highlighted." width="200">
</p>

The screenshots come from the emulator: Pebble Time 2 first, then Pebble Round 2. The meetings in them are the SDK's sample data.

## How it works

- **Alarm before each meeting.** The watch wakes up one minute before a meeting (you can change the lead time) and vibrates until you press a button or the ring time ends.
- **Meetings added late still ring.** When the lead time has already passed at the sync, the alarm rings at the meeting start.
- **End reminder, if you want it.** Off by default. One short buzz at the end of a meeting, or 2 or 5 minutes before it, on a screen that closes by itself. Start alarms come first: within a minute of one, the end reminder is left out.
- **Snooze to the start.** Up snoozes the alarm to the meeting start. The other buttons dismiss it. A touch does not dismiss it.
- **Calendar from the Pebble app.** The phone reads your meetings through the Pebble app's Calendar plugin, plans the alarms and sends them to the watch. The watch stores the plan and schedules the wakeups, so alarms ring when the phone is away.
- **Launcher glance.** The Meeting Alarm entry in the watch launcher counts down to the next meeting ("in 25 min · Team standup").

## Install

You need a Pebble Time 2 or a Pebble Round 2, and the Pebble app on the phone, with the **Calendar** plugin on and the calendars you want ticked.

- **Pebble App Store:** <https://apps.repebble.com/f74688c58490416e8a3b8630>. Open the link on your phone and install from the Pebble app.
- **GitHub Releases:** on the phone, download `meeting-alarm.pbw` from the [latest release](https://github.com/joboyx/pebble-meeting-alarm/releases/latest) and open it with the Pebble app.

Open Meeting Alarm on the watch once and allow calendar access when the phone asks. The watch then shows the planned alarms by day, with the start time, a countdown within 24 h and when the alarm rings, and the last sync.

## Use

| On the watch | Effect |
| ------------ | ------ |
| Alarm rings, press **Up** (zz) | Snooze to the meeting start (when Snooze is on). A short "Snoozed" screen confirms it. |
| Alarm rings, press another button | Dismiss. |
| Main screen, hold **Select** | Ring a test alarm with the current settings. |
| Main screen, hold **Down** | Open the Vibrations screen. |

## Settings

Open them in the Pebble app: Meeting Alarm, then the gear, then **Settings**. The page works offline. A live list shows the next alarms with the current choices. **Save and test on watch** also rings a test alarm.

| Setting | Default | Effect |
| ------- | ------- | ------ |
| Meeting alarms | On | Off cancels every alarm and sync on the watch. |
| Calendars | All on | An off calendar never rings. The page lists the calendars with events in the next 7 days. |
| Ring before the meeting | 1 min | 0, 1, 2, 5 or 10 min. 0 rings at the start. |
| Remind at the end of a meeting | Off | At the end, or 2 or 5 min before it: one short buzz. |
| Skip all-day events | On | All-day events do not ring. |
| Vibration | Reveille | Reveille, Pulse, Jackhammer, Heartbeat or Nudge. |
| Ring for up to | 2 min | 30 s, 1, 2 or 5 min. |
| Pause between repeats | 2 s | 1, 2 or 5 s. |
| Flash backlight | On | The backlight stays on while the alarm rings. |
| Snooze | On | Up snoozes the alarm to the meeting start. |
| Active hours | 8:00 AM to 5:00 PM | The hours with frequent syncs. An end at or before the start crosses midnight. |
| In active hours, sync every | 1 h | 30 min, 1, 2 or 3 h. |
| Outside active hours | 3 h | Every 3 or 6 h. |

## Vibrations screen

Hold **Down** on the main screen to open it. Each row shows the length of one round and a bar of its rhythm; a check marks the pattern in use. **Select** plays one round of the selected pattern. Hold **Select** to use that pattern: the phone saves it, and the screen shows "Using <name>". The settings page then opens with the same pattern.

## Privacy

No network access. Your calendar stays on your phone and watch. Meeting Alarm reads only the calendars that you allow in the Pebble app.

## Scope

Meeting Alarm does one job: you do not miss the start of a meeting. A change belongs here when it makes that more certain. The end reminder helps with it too: a meeting that runs over makes you late for the next one. These do not belong: Pomodoro or other timers, start alarms that stop by themselves after one buzz, and a separate vibration for each kind of event. The MIT license lets you fork the app for them.

## Limitations

- **Pebble Time 2 and Pebble Round 2 only.** The app builds for `emery` and `gabbro`. The Round 2 layout is checked on the emulator, not yet on a watch.
- **Syncs show the app.** At each sync, the watch shows Meeting Alarm for a few seconds.
- **Up to 6 alarms between syncs.** Later meetings get their alarms at the next sync. With end reminders on, the next one can take the 6th place, so with the phone away the watch may hold only the next 5 start alarms.
- **No sound.** The watch has no speaker.
- **No vibration strength setting.** The Pebble SDK sets only the on and off times of the motor.
- **Some behavior needs a real watch.** The emulator cannot prove the real calendar sync, touch, the vibration feel or wakeup launches.

## Development

Setup, the gate (`npm run check`), the emulator and the code rules are in [CONTRIBUTING.md](CONTRIBUTING.md). The watch and phone message contract is in [docs/protocol.md](docs/protocol.md).

## Security

To report a security problem, see [SECURITY.md](SECURITY.md).

## License

MIT. See [LICENSE](LICENSE).
