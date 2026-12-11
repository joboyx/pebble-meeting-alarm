# Meeting Alarm

Pebble watchapp for Pebble Time 2 (`emery`). One minute before each calendar meeting, the watch wakes up and vibrates like an alarm until you dismiss it.

Meetings come from the Pebble app's built-in Calendar plugin. The phone builds the alarm plan; the watch stores it and schedules wakeups.

## Requirements

- The Core Devices Pebble app on the phone, with the **Calendar** plugin on and the calendars you want enabled.
- Calendar access allowed for the Pebble app (phone settings) and for Meeting Alarm (asked on first sync).
- Pebble SDK: `uv tool install pebble-tool`, then `pebble sdk install latest`.

## Install on the watch

Download `meeting-alarm.pbw` from the [latest release](https://github.com/joboyx/pebble-meeting-alarm/releases/latest) on the iPhone and open it with the Pebble app. Every merge to `main` publishes a new release.

## Build and install

```bash
npm run check                         # node tests + C host tests + pebble build
pebble build                          # → build/pebble-meeting-alarm.pbw
pebble install --phone <phone-ip>     # Developer Connection on in the Pebble app
```

Without Developer Connection, send `build/pebble-meeting-alarm.pbw` to the phone and open it with the Pebble app.

## Use

- The alarm rings for up to 2 minutes; any button dismisses it (a touch does not).
- Open the app to see the planned alarms and the last sync. Long-press **Select** to fire a test alarm.

The watch ↔ phone messages are in [docs/protocol.md](docs/protocol.md).
