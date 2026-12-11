# Refresh wakeup

Each committed plan schedules a refresh wakeup (8th wakeup slot), at the latest 3 hours ahead. When it fires, the app opens with a "Syncing…" screen, first schedules a fallback refresh 20 minutes ahead, then syncs and exits. A commit replaces the fallback. A failed sync keeps it, so the plan is refreshed again later even with no phone.

## Sub-features

- `refresh-schedule` a commit logs `refresh at <unix>`, within 3 hours.
- `refresh-launch` the refresh wakeup opens the app with "Syncing…", then the app exits after the sync or after 30 s.
- `refresh-fallback` the refresh launch logs `Fallback refresh wakeup <id> at <unix>`, about 20 minutes later and at least 60 s from every alarm.
- `refresh-fallback-kept` with no phone, the sync fails and the fallback stays scheduled.

## How to get to it (user POV)

- No user action: it runs in the background while the app is closed.

## Driving it with emu

Preconditions:

- Baseline from [README.md](./README.md). `R` is the refresh time from the last `Sync: committed ... refresh at <R>` line.

- **Schedule.** Read `R` from the log. `R` minus the commit time is at most 10800 s.
- **Launch and fallback.** Not reproduced on the emulator on 2026-12-11. The tried path was: `$H press back`, `$H phone-off`, `$H qemu-logs`, `$H set-time $((R + 5))`, `$H wait 'Fallback refresh wakeup' 60`. It gave no app log. Report `not run (emulator wakeups not reproduced)` and prove it on the watch. The watch path: run `pebble logs --phone <ip>`, leave the app closed for 3 hours, then find `Fallback refresh wakeup` in the log.
- **Proof.** The commit line with `R`, then the fallback line with its time.

## Gotchas

- See the wakeup gotchas in [../SKILL.md](../SKILL.md). A forward clock jump marks wakeups as missed instead of firing them on time.
- A launch for missed wakeups can open the app for an alarm instead of the refresh.
