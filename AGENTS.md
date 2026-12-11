# Repository Guidelines

Meeting Alarm: a Pebble C watchapp plus PebbleKit JS, one platform: `emery` (Pebble Time 2). Private repo.

## Layout

| Path                   | What                                                                 |
| ---------------------- | -------------------------------------------------------------------- |
| `package.json`         | Pebble manifest (`pebble` section): UUID, `messageKeys`, `Calendar` permission; npm scripts |
| `src/c/main.c`         | Watch entry: launch reason → screen, exit rules after a wakeup launch |
| `src/c/sync.c`         | AppMessage: REQUEST_SYNC with retries, plan buffer, commit (wakeups, storage, glance) |
| `src/c/store.c`        | Persistent storage of the committed plan, last sync time, last error |
| `src/c/plan.c`         | Plan types, wakeup cookies, pure checks (plan complete, alarm for cookie, fallback refresh time) |
| `src/c/ringer.c`       | Repeating Reveille-timed vibration with backlight, 2-minute limit    |
| `src/c/alarm_window.c` | Alarm screen (title, start time, any button dismisses; touch does not) |
| `src/c/main_window.c`  | Upcoming alarms list, sync status footer, Select long press = test alarm |
| `src/c/glance.c`, `format.c` | Launcher glance slices; 12/24 h time text                     |
| `src/pkjs/index.js`    | Phone glue: Calendar plugin read, AppMessage send                    |
| `src/pkjs/plan.js`     | Pure alarm planner and message encoding (no Pebble globals)          |
| `src/pkjs/calendar.js` | Pure Calendar plugin envelope reader                                 |
| `tests/*.test.js`      | `node --test` unit tests for the pure JS modules and the release workflows |
| `tests/c/`             | Host-compiled C tests for the pure C checks (`make -C tests/c`)      |
| `docs/protocol.md`     | Watch ↔ phone message contract and plan rules: read before changing either side |
| `scripts/`             | `setup.sh` (bootstrap), `doctor.sh` (read-only readiness check)      |
| `.github/workflows/`   | CI runs the gate; a green merge to `main` is released                |

## Commands

```bash
scripts/setup.sh                           # fresh clone or worktree: pebble-tool + SDK through uv, then the doctor
npm run check                              # the gate: node tests, host C tests, pebble build (CI runs the same)
pebble install --emulator emery --logs     # emulator; its phone side returns SDK sample calendar events
pebble install --phone <phone-ip>          # real watch through the phone's Developer Connection
```

Drive and prove a change on the emulator with the `meetingalarm-verify` skill and its helper (`.agents/skills/meetingalarm-verify/scripts/emu`).

## Definition of done

1. `npm run check` passes.
2. The `meetingalarm-verify` skill proved the change in the running app: on the emulator, and on the watch for the items that skill names as watch only (real calendar, touch, vibration, wakeup launches).
3. A change to a message key or the plan rules updated `docs/protocol.md`, both sides and the tests in the same change. A change to a surface the verify skill drives (a button, a screen text, a log line it waits on) updated the skill and its `features/` map in the same change.
4. A merge to `main` is a release: CI bumps the version, tags and publishes the `.pbw`. Nobody tags or publishes by hand.

## Rules

- PebbleKit JS runs in the phone app's JS engine: keep `src/pkjs/` in ES5 (`var`, `function`), CommonJS `require`.
- Keep planning logic in `plan.js` and test it there with literal times; `index.js` holds only Pebble API glue.
- No fake calendar data outside `tests/`. The emulator's sample events are emulator data: label them so in any proof.
- One `emery` emulator per user: a second one writes the same flash file. Do not start one beside an emulator another session runs.

## Skills

| Job                                                      | Skill                 |
| -------------------------------------------------------- | --------------------- |
| Make a fresh clone or worktree ready; a check names a missing tool | `meetingalarm-setup`  |
| Prove a change in the running app (emulator, then watch) | `meetingalarm-verify` |
