---
name: meetingalarm-verify
description: 'Drives Meeting Alarm on the emulator (Pebble Time 2 or Round 2) the way a user does and captures proof. Use when verifying a Meeting Alarm change.'
---

# Verify Meeting Alarm

`npm run check` proves the pure logic and that the app builds. This skill proves the change in the running app: it installs the build on the Pebble Time 2 (`emery`) or Pebble Round 2 (`gabbro`) emulator, drives it with the watch buttons, and saves logs and screenshots. The helper `scripts/emu` (in this skill folder) wraps every step; run `scripts/emu help` for its commands.

The emulator proves the watch screens, the buttons, the sync protocol, and the settings page round trip (`pebble emu-app-config`, **step 5**). The emulator does not prove these items. Prove them on the physical watch (**step 7**):

- The real Calendar sync through the phone's Pebble app.
- The settings page as the phone's Pebble app opens it (gear → **Settings**), and its look on a phone screen.
- The touchscreen: a touch does not dismiss an alarm.
- The vibration and backlight feel.
- Launches by a wakeup (meeting alarm, refresh) on the Pebble Time 2. The `gabbro` emulator fires them in real time. See the gotchas.

## Platforms

The helper drives `emery` by default. For the Pebble Round 2, `export EMU_PLATFORM=gabbro` before step 2 and use a new `$EV`; write `gabbro` for `emery` in the raw `pebble` commands below. Prove a change to a screen on both platforms. The feature recipes describe the Pebble Time 2 screens. The buttons, log lines and texts are the same on the Round 2; the layout differs:

- **Lists:** the selected row stays in the middle of the screen. On the main screen, the rows above and below it show only the start time and the title, centred. On Vibrations, they are narrower.
- **Bottom bar:** the sync line and the Vibrations status line are centred in a taller bar. A long sync error ends in `…`; a long Vibrations status wraps to two lines.
- **Full-screen messages and alarms:** the hint at the bottom sits higher, and a long title is narrower.
- **Fail:** the edge of the circle cuts a letter, a bell or a countdown.

## 1. Gate

`npm run check` passes (node tests, host C tests, `pebble build`). The build it leaves in `build/` is the build under test.

## 2. Doctor (fail closed)

```bash
H=.agents/skills/meetingalarm-verify/scripts/emu
export EV="${TMPDIR:-/tmp}/meetingalarm-verify/$(date +%F)-<topic>"; mkdir -p "$EV"
{ git rev-parse HEAD 2>/dev/null || echo "no commit"; git status --short; } > "$EV/commit.txt"
$H doctor
```

Each `FAIL` stops the run: report the line and do not drive. `build fresh` fails when a source file is newer than the `.pbw` (run `pebble build`). `emulator` fails when a QEMU of the same platform that this run did not start is running. There is one emulator flash file per platform and user. A second emulator writes the same file, so never drive or start beside it. Stop it only when you can show it is a leftover (no client connected: `lsof -nP -p <pid> | grep ESTABLISHED` is empty) and say so in the report.

## 3. Capabilities

Run `$H caps` before every proof run and keep its output (`$H caps | tee "$EV/caps.txt"`). Each proof needs bring up, drive, inspect, screenshot and cleanup. A `MISSING` line for one of these stops the run. Recording is always missing and is not needed: take one screenshot per state.

Setup check list for an unattended worker: `scripts/doctor.sh` prints every line `ok` (uv, pebble-tool, an active SDK, Node 18+, a C compiler). `jq` and `pgrep` are on `PATH` (`command -v jq pgrep`). The emulator opens a window, so it needs a desktop session (macOS, or Linux with a display).

## 4. Launch

```bash
$H up                                                    # install + log stream; ready at "App install succeeded"
$H wait 'Sync: committed|Sync: alarms off|Sync: phone error|no answer from the phone' 60
```

`up` retries once on `Connection refused` while QEMU boots. Each launch of the app syncs. With the phone side up, the log shows `pkjs> Meeting Alarm: <n> events, <m> alarms, refresh at <unix>`, then `Sync: settings on 1, …` and `Sync: committed <k> of <m> alarms, refresh at <unix>`. When an earlier run saved alarms Off, the sync ends with `Sync: alarms off; every wakeup cancelled` instead: turn them on with the settings recipe in step 5. The emulator's phone side keeps the settings saved in earlier runs. The emulator's phone side has a Calendar plugin that returns **SDK sample events** (for example "Design review", "Lunch with Sam"). Call them "emulator sample data" in every report and screenshot caption, never meetings.

## 5. Drive

One action, then one wait or screenshot, then the next action. `wait` reads only log lines written after the last action. Feature recipes are in [features/](features/README.md). A full sweep runs them in index order and ends with `multi-surface-journeys.md`.

```bash
$H shot 01-main                 # main screen
$H press select 1000            # long press Select: test alarm
$H shot 02-test-alarm           # dark screen, blue ring, "starts in 1 min", "Test alarm"; action bar zz on Up, ✕ on Select and Down
$H press down                   # dismiss
$H shot 03-after-dismiss        # back on the main screen
```

Read every screenshot (open the PNG) and write what it shows in `$EV/steps.log` (one line per screenshot). A saved file alone proves nothing.

### Settings page on the emulator

`pebble emu-app-config --emulator emery` asks the emulator's phone side for the page, writes it to `~/pebble-tool-emu-app-config-*.html`, opens that file with `BROWSER`, and serves the return URL until the page closes. The page reads `return_to` from its URL, so **Save** and **Save and test on watch** reach the watch as on a phone. Drive the page in a headless browser (`agent-browser`). First write `$EV/browser.sh` (executable), a `BROWSER` stand-in that only records the URL:

```sh
#!/bin/sh
printf '%s\n' "$1" > "$EV/config-url.txt"
```

```bash
chmod +x "$EV/browser.sh"; rm -f "$EV/config-url.txt"
(BROWSER="$EV/browser.sh" pebble emu-app-config --emulator emery > "$EV/app-config.txt" 2>&1 &)   # runs until the page closes
AB="agent-browser --session meetingalarm"
$AB open "$(cat "$EV/config-url.txt")"          # wait until the file has the URL
$AB snapshot -i                                 # switches, chips, Save buttons with refs
$AB click @e1                                   # for example the "Meeting alarms" switch
$AB screenshot "$EV/page-01.png"
$AB find role button click --name "Save" --exact   # or --name "Save and test on watch"
$H wait 'Sync: committed|Sync: alarms off' 60
$H shot 04-after-save
```

The log shows `pkjs> Meeting Alarm: settings saved` (`settings saved, test alarm asked` for **Save and test on watch**), then `Sync: settings on <0|1>, …` and `Sync: committed …` or `Sync: alarms off; every wakeup cancelled`. `$EV/app-config.txt` holds the `GET /close?<json>` line with the saved choices. Close the browser session with `$AB close`. Run `emu-app-config` only while the phone side is up: after `$H phone-off`, `--emulator` starts a second emulator.

### Log lines

Watch (`<file>:<line>> ` prefix in `logs.txt`):

| Line | When |
| ---- | ---- |
| `Sync: settings on %d, pattern %ld, ring %ld s, pause %ld ms, backlight %d, snooze %d` | Each sync: the settings message stored |
| `Sync: alarms off; every wakeup cancelled` | The settings message had alarms Off |
| `Sync: committed %d of %ld alarms, refresh at %ld` | A complete plan was committed |
| `Sync: an alarm is about to ring; kept old plan` | A complete plan arrived within 35 s before a stored alarm or snooze: the old plan and its wakeups stay |
| `Sync: alarm %d at %ld already rang; left out` | The plan had an alarm at the start of a meeting that already rang |
| `Sync: snooze at %ld refused: %ld; dropped` | A commit could not schedule the pending snooze again (for example its time passed); the snooze is forgotten |
| `Sync: end reminder %d at %ld is beside an alarm; left out` | The plan had an end reminder within 60 s of a start alarm that rings, or of the snooze |
| `End reminder: meeting ends at %ld` | An end reminder opened its screen and buzzed |
| `Snooze at %ld replaces an end reminder` | Up snoozed to a time within 60 s of an end reminder: the reminder left the plan |
| `Test alarm` | Select long press, or TEST_ALARM from the phone |
| `Snooze wakeup %ld at %ld` | Up snoozed the alarm: wakeup id and snooze time |
| `Snooze at %ld refused: a snooze is pending, or another wakeup is within 60 s` | Up was refused: another snooze is still pending, or an alarm or the refresh is within 60 s |
| `Snooze at %ld refused: %ld` | The Wakeup API refused the snooze wakeup (error code) |
| `Vibe preview: pattern %ld, %lu steps, %lu ms` | Select on the Vibrations screen: one round of that pattern started |
| `Pattern pick %ld: phone ACK, stored` | Select long press on the Vibrations screen: the phone ACKed PATTERN_PICK, the watch uses the pattern |
| `Pattern pick %ld not saved: %d` | PATTERN_PICK could not be sent or got no ACK (AppMessage result code) |

Screens (read them in the screenshot; colours come from `src/c/theme.h`):

| Screen | What it shows |
| ------ | ------------- |
| Main list | Status bar clock; a header per day (`TODAY`, `TOMORROW · SAT`, then the weekday); per meeting a bell, the start time in large numerals, a pill "in 25 min" / "in 1 h 55" within 24 h, the title, "Alarm 12:59 · 1 min before"; footer "✓ Synced <time>", "! <error>" or "Not synced yet" |
| Sync running | Footer "Syncing with phone…" with a short bar moving along its top edge (also at once when a refresh wakeup fires with the main screen open) |
| Empty plan | Calendar icon in a blue disc, "No meetings ahead", "Next check with your calendar at <time>" |
| Off | Slashed bell in a grey disc, "Alarms are off", "Turn them on in the Pebble app settings", bottom hint "Hold Down: vibrations" |
| Alarm, before the start | Black background, white text: clock, white bell on a navy disc in pulsing blue rings, start time, "starts in 1 min" in blue, title (test alarm: "<pattern> · up to <limit>" in grey); navy action bar with a white zz on Up while Up snoozes (until 30 s before the start), white ✕ on Select and Down |
| Alarm, at the start | Same layout, rings and "starting now" in pink-red, no zz (Up dismisses) |
| Snooze refused | "Can't snooze: another alarm is due" in orange in place of "starts in", no zz |
| Snoozed | Navy fill, zz badge, "Snoozed", "rings again at", the time, the title; 1.5 s, then the same exit as a dismiss |
| Missed | Black background, slashed bell on a navy disc, "Missed" in orange, the title, "started <time>", hint "Any button: close" |
| End reminder | Black background: white clock icon on a navy disc, the end time, "ends in 5 min" or "ends now" in blue, the title; no action bar; closes after 10 s ("Closing…" while the sync still runs) |
| Vibrations | Per pattern the name (a check on the one in use), the round length ("15.1 s", "Saving…" while the phone answers) and a rhythm bar |
| Launcher glance | "in 25 min · <title>"; 24 h or more ahead "<weekday> <time> · <title>"; "No meetings"; "Alarms off" |

Phone side (`pkjs> ` prefix): `Meeting Alarm: settings saved` or `Meeting Alarm: settings saved, test alarm asked` (the page closed with a result), `Meeting Alarm: alarms off` (a sync with alarms Off), `Meeting Alarm: <n> events, <m> alarms, refresh at <unix>`, `Meeting Alarm: pattern picked <n>` (PATTERN_PICK saved) or `Meeting Alarm: pattern pick <value> rejected` (no PATTERN id).

## 6. Evidence

`EV` is outside the repo, so evidence never lands in a commit. It holds `commit.txt`, `caps.txt`, `logs.txt` (app and phone-side logs), `steps.log` (each action with its time) and the screenshots. Proof standards:

- **User path.** Buttons through `emu press`, launches through install or the launcher. Never call app internals.
- **Trigger and end state.** The `steps.log` line of the action, then the screenshot or log line that follows it.
- **Side effects.** A sync proof needs the `Sync: committed` line and the list on screen. A dismiss proof needs the screen after the button.
- **Unknown stays unknown.** A step that did not run, or ran on the emulator for a watch-only item, is `not run` or `emulator only`, never a pass.

## 7. Physical watch

Install with `pebble install --phone <phone-ip> --logs` (Developer Connection on in the Pebble app). Read logs with `pebble logs --phone <phone-ip>`. Ask the operator for each physical step, one at a time, with the exact thing to check (for example "touch the alarm screen: it keeps ringing"). Write each answer to `$EV/operator.txt`. With no answer, the item is `not checked`.

## 8. Cleanup

```bash
$H down          # stops our log stream and only the QEMU this run recorded
ls "$EV"         # the evidence is still there
```

Run `down` after a failed run too. `down` never stops an emulator that this run did not start. It reports a leftover pypkjs and does not stop it.

## Learned gotchas

When a step in this skill fails or misleads and you verify the fix in the same session, add one dated line here: the symptom, then the fix. When gotchas collect around one cause, fix the cause in the tool and delete them.

- 2026-12-11: `pebble screenshot --emulator emery` after pypkjs was stopped started a second emulator on the same flash file. After `emu phone-off`, the helper talks to QEMU directly (`--qemu localhost:<port>`).
- 2026-12-11: `pebble emu-bt-connection --emulator emery --connected no` did not stop AppMessage: the phone side still answered a sync. To simulate "phone away", use `emu phone-off`.
- 2026-12-11: a pending wakeup did not fire after `emu-set-time` moved the clock to 15 s before it. It also did not fire in real time later. At the next clock change, the firmware showed "While your Pebble was off wakeup events occurred for: Meeting Alarm" and sometimes launched the app for a missed alarm. A refresh launch (`Fallback refresh wakeup <id> at <t>`) was not reproduced. Until a run proves a recipe, prove wakeup launches on the physical watch.
- 2026-12-24: the `gabbro` emulator fired a meeting alarm on time from the watchface: plan committed 40 s ahead, app closed with Back, clock never moved. It rang at the planned second, and the missed screen came at the end of the ring time. The same run on `emery` did not fire, with this build and with v1.9.0. Prove the alarm logic on `gabbro`, and do not use `set-time` in that run.
- 2026-12-11: `emu down` while the phone side saved settings (a settings page Save, or a pattern pick) left the emulator's PebbleKit JS `localStorage` half written. The next launch threw a JSON `SyntaxError` when it read the settings.
- 2026-12-12: waiting for the `Sync:` line did not help: `emu down` 40 s after the last save still broke the store. Cause: the store is a Python `dbm.dumb` file, and the phone side writes its index (`<app uuid>.dir`) only when it closes, and `down` kills it before that. When a save makes the settings JSON shorter, the stale index keeps the old length and the JSON gets a trailing `}`. Expect this after every run that saved settings. To recover, stop the emulator, then delete the app's store files `<app uuid>.dat`, `.dir` and `.bak` in the `localStorage` folder of the emulator's phone side. That folder is `localstorage/` next to `qemu_spi_flash.bin` in the SDK's per-platform data folder (`<data dir>/<sdk version>/emery/`, where the data dir is `~/Library/Application Support/Pebble SDK` on macOS and `~/.pebble-sdk` or `${XDG_DATA_HOME:-~/.local/share}/pebble-sdk` on Linux). The next launch uses the default settings. Save the wanted settings again with the step 5 recipe. When only the length is stale, setting the length in the `.dir` line (`'settings', (0, <n>)`) to the real JSON length keeps the saved settings instead.
- 2026-12-12: after Up snoozes, the "Snoozed" confirmation holds 1.5 s and any button closes it. A `press select 1000` in that time closes the confirmation and fires no test alarm. Take the screenshot right after `press up`; read the main screen before the next press.
- 2026-12-11: QEMU's protocol port takes one client. `pebble logs --qemu` blocks `emu-set-time --qemu`. The helper stops its own QEMU log stream before a direct-QEMU command.
- 2026-12-24: in some sessions no button press reached the app (Back did nothing, the clock on screen kept moving). After a press that opens or leaves a screen, check the log or a screenshot; when nothing changed, press again or start a new session.
