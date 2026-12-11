# Refresh wakeup

Each committed plan schedules a refresh wakeup (8th wakeup slot). In v1.0.0 it is at the latest 3 hours ahead. Added in v1.1.0: it is the next sync slot on the clock of the settings page's intervals (by default every 1 h from 8:00 AM to 5:00 PM, every 3 h outside), or right after the 6th alarm when 6 alarms fill the plan; with alarms off there is none ([off-state.md](./off-state.md)). When it fires, the app opens with a "Syncing…" screen, first schedules a fallback refresh 20 minutes ahead, then syncs and exits. A commit replaces the fallback. A failed sync keeps it, so the plan is refreshed again later even with no phone.

## Sub-features

- `refresh-schedule` a commit logs `refresh at <unix>`: within 3 hours in v1.0.0; from v1.1.0 the next sync slot (with no saved settings, within 3 hours).
- `refresh-launch` the refresh wakeup opens the app with "Syncing…", then the app exits after the sync or after 30 s.
- `refresh-fallback` the refresh launch logs `Fallback refresh wakeup <id> at <unix>`, about 20 minutes later and at least 60 s from every alarm.
- `refresh-fallback-kept` with no phone, the sync fails and the fallback stays scheduled.
- `refresh-open-app` a refresh wakeup while the user has the main screen open starts the sync there: the footer shows "Syncing with phone…" and the moving bar at once.

## How to get to it (user POV)

- No user action: it runs in the background while the app is closed.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). `R` is the refresh time from the last `Sync: committed ... refresh at <R>` line.

- **Schedule.** Read `R` from the log. `R` minus the commit time is at most 10800 s. From v1.1.0 (emulator defaults): `R` is on the hour, unless 6 alarms fill the plan or the 60 s spacing from an alarm moves it.
- **Launch and fallback.** Not reproduced on the emulator on 2026-12-11. The tried path was: `$H press back`, `$H phone-off`, `$H qemu-logs`, `$H set-time $((R + 5))`, `$H wait 'Fallback refresh wakeup' 60`. It gave no app log. Report `not run (emulator wakeups not reproduced)` and prove it on the watch. The watch path: run `pebble logs --phone <ip>`, leave the app closed for 3 hours, then find `Fallback refresh wakeup` in the log.
- **Open app.** Not run on the emulator: it needs the refresh wakeup to fire, which the clock jump above does not reproduce. Watch path: keep the main screen open across `R` and check that the footer shows the moving bar at `R`.
- **Proof.** The commit line with `R`, then the fallback line with its time.

## Gotchas

- See the wakeup gotchas in [../SKILL.md](../SKILL.md). A forward clock jump marks wakeups as missed instead of firing them on time.
- A launch for missed wakeups can open the app for an alarm instead of the refresh.
