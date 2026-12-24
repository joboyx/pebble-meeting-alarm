# Meeting Alarm verification map

This directory is the maintained list of what to verify in Meeting Alarm: the main screen, the calendar sync, the test alarm, the meeting alarm, the refresh wakeup and the launcher glance, plus (added in v1.1.0) the settings page in the phone's Pebble app, snooze and the off state, and (added in v1.2.0) the vibration picker on the watch. Read this index before you drive the app. Then use the matching feature file as the recipe.

The settings page has an emulator path: `pebble emu-app-config` opens it in a headless browser, and **Save** reaches the watch ([../SKILL.md](../SKILL.md) step 5, "Settings page on the emulator"). So the settings round trip, the off state and the test alarm from the page run on the emulator. The page as the phone's Pebble app opens it, and the real calendars in it, stay `watch only`. The emulator's phone side keeps the settings that earlier runs saved; with none saved, it plans with the defaults.

## Baseline preconditions

- `npm run check` passes on the code under test.
- `EV` is set and `H=.agents/skills/meetingalarm-verify/scripts/emu` ([../SKILL.md](../SKILL.md) step 2).
- `$H doctor` prints only `ok` lines, and `$H up` installed the build. The log has a `Sync: committed` line.
- The phone side is up (`$H doctor` shows `phone side up`) unless a recipe stops it.
- Times on screen are the emulator clock. The calendar entries are **emulator sample data**.

## Driving conventions

- Drive every step through `$H` (`press`, `shot`, `set-time`, `wait`), one action at a time.
- Buttons: `back`, `up`, `select`, `down`. A long press is `$H press select 1000` (or `down 1000`).
- Wait on log lines (`$H wait '<regex>'`) or read a screenshot. Never sleep and guess.
- Read each screenshot and write what it shows in `$EV/steps.log`.

## Proof and skip reporting

- Save the action (`steps.log`) and the end state (screenshot or log line).
- Report each sub-feature as `pass`, `fail`, `not run` (with the reason) or `watch only` (needs the physical watch, [../SKILL.md](../SKILL.md) step 7).
- Do not report a sub-feature as verified through a different path than the one its file names.

## Feature entry contract

Each feature file starts with an H1 title and one paragraph about the user-visible behavior. Then it has exactly four H2 sections in this order: `Sub-features`, `How to get to it (user POV)`, `Driving it with emu`, `Gotchas`.

## Features

- [Main screen](./main-screen.md): the list of planned alarms by day with countdowns, the empty state with the next sync time, and the sync footer with its moving bar.
- [Alarm screen](./alarm-screen.md): added after v1.2.0. The looks of a ringing alarm (before and at the start), the action bar, the snooze confirmation and the missed screen.
- [Calendar sync](./calendar-sync.md): the plan from the phone on each launch, the commit, and the phone-away and error paths.
- [Settings page](./settings-page.md): added in v1.1.0. Calendars, lead time, all-day events, vibration, ring limit, pause, backlight, snooze, active hours and sync intervals, the On/Off switch, the live dry run, Save, and Save and test on watch.
- [Vibration picker](./vibration-picker.md): added in v1.2.0. Down long press opens the Vibrations screen: Select plays one round of a pattern, Select long press uses it once the phone saved it.
- [Test alarm](./test-alarm.md): Select long press (or Save and test on watch) rings a test alarm with the saved vibration and limit. Up snoozes it to now + 1 minute; the other buttons dismiss it.
- [Meeting alarm](./meeting-alarm.md): the wakeup the lead time before a meeting rings with the saved alarm settings, and dismiss closes the app.
- [End reminder](./end-reminder.md): added after v1.10.0. Off by default. One short buzz at the end of a meeting, or 2 or 5 min before it, on a screen that closes by itself.
- [Snooze](./snooze.md): added in v1.1.0. Up on a meeting or test alarm rings it again at the meeting start, or shows "Can't snooze: another alarm is due" (another snooze pending, or another wakeup within 60 s).
- [Off state](./off-state.md): added in v1.1.0. With alarms off, nothing rings or syncs, and the app shows "Alarms are off".
- [Refresh wakeup](./refresh-wakeup.md): the planned refresh and the fallback refresh when a sync fails.
- [Launcher glance](./launcher-glance.md): a countdown to the next meeting in the watch launcher, "No meetings", or "Alarms off".
- [Multi-surface journeys](./multi-surface-journeys.md): install, sync, list, test alarm and exit in one path. A full sweep ends here.
