---
name: meetingalarm-verify
description: 'Drives Meeting Alarm on the emery emulator the way a user does and captures proof. Use when verifying a Meeting Alarm change.'
---

# Verify Meeting Alarm

`npm run check` proves the pure logic and that the app builds. This skill proves the change in the running app: it installs the build on the Pebble Time 2 (`emery`) emulator, drives it with the watch buttons, and saves logs and screenshots. The helper `scripts/emu` (in this skill folder) wraps every step; run `scripts/emu help` for its commands.

The emulator proves the watch screens, the buttons and the sync protocol. The emulator does not prove these items. Prove them on the physical watch (**step 7**):

- The real Calendar sync through the phone's Pebble app.
- The touchscreen: a touch does not dismiss an alarm.
- The vibration and backlight feel.
- Launches by a wakeup (meeting alarm, refresh). See the gotchas.

## 1. Gate

`npm run check` passes (node tests, host C tests, `pebble build`). The build it leaves in `build/` is the build under test.

## 2. Doctor (fail closed)

```bash
H=.agents/skills/meetingalarm-verify/scripts/emu
export EV="${TMPDIR:-/tmp}/meetingalarm-verify/$(date +%F)-<topic>"; mkdir -p "$EV"
{ git rev-parse HEAD 2>/dev/null || echo "no commit"; git status --short; } > "$EV/commit.txt"
$H doctor
```

Each `FAIL` stops the run: report the line and do not drive. `build fresh` fails when a source file is newer than the `.pbw` (run `pebble build`). `emulator` fails when an emery QEMU that this run did not start is running. There is one emulator flash file per user. A second emulator writes the same file, so never drive or start beside it. Stop it only when you can show it is a leftover (no client connected: `lsof -nP -p <pid> | grep ESTABLISHED` is empty) and say so in the report.

## 3. Capabilities

Run `$H caps` before every proof run and keep its output (`$H caps | tee "$EV/caps.txt"`). Each proof needs bring up, drive, inspect, screenshot and cleanup. A `MISSING` line for one of these stops the run. Recording is always missing and is not needed: take one screenshot per state.

Setup check list for an unattended worker: `scripts/doctor.sh` prints every line `ok` (uv, pebble-tool, an active SDK, Node 18+, a C compiler). `jq` and `pgrep` are on `PATH` (`command -v jq pgrep`). The emulator opens a window, so it needs a desktop session (macOS, or Linux with a display).

## 4. Launch

```bash
$H up                                                    # install + log stream; ready at "App install succeeded"
$H wait 'Sync: committed|Sync: phone error|no answer from the phone' 60
```

`up` retries once on `Connection refused` while QEMU boots. Each launch of the app syncs. With the phone side up, the log shows `pkjs> Meeting Alarm: <n> events, <m> alarms, refresh at <unix>`, then `Sync: committed <k> of <m> alarms, refresh at <unix>`. The emulator's phone side has a Calendar plugin that returns **SDK sample events** (for example "Design review", "Lunch with Sam"). Call them "emulator sample data" in every report and screenshot caption, never meetings.

## 5. Drive

One action, then one wait or screenshot, then the next action. `wait` reads only log lines written after the last action. Feature recipes are in [features/](features/README.md). A full sweep runs them in index order and ends with `multi-surface-journeys.md`.

```bash
$H shot 01-main                 # main screen
$H press select 1000            # long press Select: test alarm
$H shot 02-test-alarm           # orange screen, "Test alarm", "Any button: dismiss"
$H press down                   # dismiss
$H shot 03-after-dismiss        # back on the main screen
```

Read every screenshot (open the PNG) and write what it shows in `$EV/steps.log` (one line per screenshot). A saved file alone proves nothing.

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
- 2026-12-11: QEMU's protocol port takes one client. `pebble logs --qemu` blocks `emu-set-time --qemu`. The helper stops its own QEMU log stream before a direct-QEMU command.
