# Repository Guidelines

Meeting Alarm: a Pebble C watchapp plus PebbleKit JS, two platforms: `emery` (Pebble Time 2, 200 × 228) and `gabbro` (Pebble Round 2, round 260 × 260). `src/c/layout.h` holds the values that differ. MIT licensed; contributor rules in `CONTRIBUTING.md`.

## Layout

| Path                   | What                                                                 |
| ---------------------- | -------------------------------------------------------------------- |
| `package.json`         | Pebble manifest (`pebble` section): UUID, `messageKeys`, `Calendar` permission; npm scripts |
| `src/c/main.c`         | Watch entry: launch reason → screen, exit rules after a wakeup launch |
| `src/c/sync.c`         | AppMessage: REQUEST_SYNC with retries, settings message (Off cancels every wakeup), plan buffer, commit (wakeups, storage, glance), TEST_ALARM, PATTERN_PICK (stored on the phone's ACK) |
| `src/c/store.c`        | Persistent storage of the committed plan, last sync time, last error, alarm settings, the one snoozed alarm, the meetings that rang |
| `src/c/plan.c`         | Plan types, wakeup cookies, pure checks (plan complete, alarm for cookie, refresh time moved clear of the other wakeups, snooze time and snooze check, hold before a ring, repeat check) |
| `src/c/pattern.c`      | Vibration pattern tables in PATTERN id order, one round of a pattern (pure); `scripts/build-settings-page.js` reads the tables for the page |
| `src/c/ringer.c`       | Repeating vibration in the chosen pattern, pause between repeats, ring length limit, optional backlight; one-round preview |
| `src/c/alarm_window.c` | Alarm screen, house dark: hero start time, bell in pulsing rings (blue before the start, pink-red at it), action bar (Up = zz snoozes to the meeting start until 30 s before it, Select and Down = ✕ dismiss; touch does not); ringing before and at the start, snoozed confirmation, missed screen |
| `src/c/end_window.c`   | End reminder screen: meeting end, "ends in 5 min" or "ends now", one short buzz, closes after 10 s |
| `src/c/main_window.c`  | Upcoming alarms by day (status bar clock, LECO start time, countdown pill, alarm line), sync footer with a moving bar while syncing, empty and off screens, Select long press = test alarm, Down long press = Vibrations screen |
| `src/c/vibration_window.c` | Vibrations screen: the patterns with round length and rhythm bar, a check on the one in use; Select plays one round, Select long press sends PATTERN_PICK |
| `src/c/glance.c`, `format.c` | Launcher glance slices (countdown to each meeting, "No meetings", "Alarms off"); 12/24 h time text |
| `src/c/theme.h`        | Every screen colour by name: change the palette here only |
| `src/c/ui_logic.c`     | Pure screen rules: countdown and alarm-line text, day sections, glance template, rhythm-bar blocks, alarm look |
| `src/c/draw.c`         | Drawn icons (bell, slash, check, calendar) and the LECO hero time |
| `resources/images/`    | Launcher icon; action bar icons (1-bit palette, recoloured from `theme.h` at run time) |
| `src/pkjs/index.js`    | Phone glue: Calendar plugin read, AppMessage send, settings page open and save, PATTERN_PICK save |
| `src/pkjs/plan.js`     | Pure alarm planner, settings defaults, next sync time, dry run and message encoding (no Pebble globals) |
| `src/pkjs/calendar.js` | Pure Calendar plugin envelope reader                                 |
| `src/pkjs/settings.js` | Pure settings page round trip: builds the `data:` URL with the page input, parses the page result, applies a pattern picked on the watch |
| `src/settings/settings.html` | Settings page template (the build inlines `plan.js` and the patterns) |
| `tests/*.test.js`      | `node --test` unit tests for the pure JS modules and the release workflows |
| `tests/c/`             | Host-compiled C tests for the pure C checks, the vibration patterns and the screen rules (`make -C tests/c`) |
| `docs/protocol.md`     | Watch ↔ phone message contract and plan rules: read before changing either side |
| `scripts/`             | `setup.sh` (bootstrap), `doctor.sh` (read-only readiness check), `build-settings-page.js` (below), `tag-release.sh` (next version and tag; the release workflow runs it), `release-notes.sh` (commit subjects to user release notes) |
| `scripts/build-settings-page.js` | Writes the gitignored `src/pkjs/settings_page.js` (template + `plan.js` + patterns) during `pebble build` |
| `.github/workflows/`   | CI runs the gate; a green merge to `main` is released                |

## Commands

```bash
scripts/setup.sh                           # fresh clone or worktree: pebble-tool + SDK through uv, then the doctor
npm run check                              # the gate: node tests, host C tests, pebble build (CI runs the same)
pebble install --emulator emery --logs     # emulator (or gabbro); its phone side returns SDK sample calendar events
pebble install --phone <phone-ip>          # real watch through the phone's Developer Connection
```

Drive and prove a change on the emulator with the `meetingalarm-verify` skill and its helper (`.agents/skills/meetingalarm-verify/scripts/emu`).

## Definition of done

1. `npm run check` passes.
2. The `meetingalarm-verify` skill proved the change in the running app: on the emulator, and on the watch for the items that skill names as watch only (real calendar, the settings page as the Pebble app opens it, touch, vibration, wakeup launches).
3. A change to a message key or the plan rules updated `docs/protocol.md`, both sides and the tests in the same change. A change to a surface the verify skill drives (a button, a screen text, a log line it waits on) updated the skill and its `features/` map in the same change.
4. A merge to `main` is a release: CI bumps the version, tags and publishes the `.pbw`. Nobody tags or publishes by hand.

## Rules

- PebbleKit JS runs in the phone app's JS engine: keep `src/pkjs/` in ES5 (`var`, `function`), CommonJS `require`.
- Keep planning logic in `plan.js` and test it there with literal times; `index.js` holds only Pebble API glue.
- No fake calendar data outside `tests/`. The emulator's sample events are emulator data: label them so in any proof.
- One emulator per platform and user: a second one writes the same flash file. Do not start one beside an emulator another session runs.
- Made-up names only in tests, fixtures, docs, code comments and commit messages: calendars `Work`, `Home`, `Team`; meetings `Budget review`, `Team standup`; accounts `user@example.com`. Never copy a real person, employer, account or calendar entry from the phone, a log or a screenshot into the repo.
- A maintainer-side leak gate may check commits and pushes through the `pre-commit`, `commit-msg` and `pre-push` hooks in `.git/hooks`. When hooks are installed, keep them on: no `--no-verify`, no edits to the hooks. A hook hit is a stop: fix the text, never the hook.

## Skills

| Job                                                      | Skill                 |
| -------------------------------------------------------- | --------------------- |
| Make a fresh clone or worktree ready; a check names a missing tool | `meetingalarm-setup`  |
| Prove a change in the running app (emulator, then watch) | `meetingalarm-verify` |
