# Meeting Alarm verification map

This directory is the maintained list of what to verify in Meeting Alarm: the main screen, the calendar sync, the test alarm, the meeting alarm, the refresh wakeup and the launcher glance. Read this index before you drive the app. Then use the matching feature file as the recipe.

## Baseline preconditions

- `npm run check` passes on the code under test.
- `EV` is set and `H=.agents/skills/meetingalarm-verify/scripts/emu` ([../SKILL.md](../SKILL.md) step 2).
- `$H doctor` prints only `ok` lines, and `$H up` installed the build. The log has a `Sync: committed` line.
- The phone side is up (`$H doctor` shows `phone side up`) unless a recipe stops it.
- Times on screen are the emulator clock. The calendar entries are **emulator sample data**.

## Driving conventions

- Drive every step through `$H` (`press`, `shot`, `set-time`, `wait`), one action at a time.
- Buttons: `back`, `up`, `select`, `down`. A long press is `$H press select 1000`.
- Wait on log lines (`$H wait '<regex>'`) or read a screenshot. Never sleep and guess.
- Read each screenshot and write what it shows in `$EV/steps.log`.

## Proof and skip reporting

- Save the action (`steps.log`) and the end state (screenshot or log line).
- Report each sub-feature as `pass`, `fail`, `not run` (with the reason) or `watch only` (needs the physical watch, [../SKILL.md](../SKILL.md) step 7).
- Do not report a sub-feature as verified through a different path than the one its file names.

## Feature entry contract

Each feature file starts with an H1 title and one paragraph about the user-visible behavior. Then it has exactly four H2 sections in this order: `Sub-features`, `How to get to it (user POV)`, `Driving it with emu`, `Gotchas`.

## Features

- [Main screen](./main-screen.md): the list of planned alarms, the empty state, and the sync footer.
- [Calendar sync](./calendar-sync.md): the plan from the phone on each launch, the commit, and the phone-away and error paths.
- [Test alarm](./test-alarm.md): Select long press rings a test alarm, a button dismisses it, and the 2-minute limit.
- [Meeting alarm](./meeting-alarm.md): the wakeup 1 minute before a meeting rings, and dismiss closes the app.
- [Refresh wakeup](./refresh-wakeup.md): the planned refresh and the fallback refresh when a sync fails.
- [Launcher glance](./launcher-glance.md): the next alarm in the watch launcher.
- [Multi-surface journeys](./multi-surface-journeys.md): install, sync, list, test alarm and exit in one path. A full sweep ends here.
