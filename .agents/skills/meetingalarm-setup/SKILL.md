---
name: meetingalarm-setup
description: 'Makes a fresh clone or worktree ready for the gate and the emulator. Use when starting on a new checkout or when a check names a missing tool.'
---

# Set up Meeting Alarm

Run `scripts/setup.sh`. It needs `uv`. When they are missing, it installs pebble-tool (`uv tool install pebble-tool`) and the Pebble SDK (`pebble sdk install latest`), then runs the doctor. It is safe to run again.

Done when `scripts/doctor.sh` prints every line `ok`: uv, pebble-tool, an active SDK, Node 18 or later, a C compiler, and the `.claude/skills` link. It is read-only. Each `FAIL` line names its fix. Node and the C compiler are not installed by the script: install them with the system package manager.

## Learned gotchas

When a step in this skill fails or misleads and you verify the fix in the same session, add one dated line here: the symptom, then the fix. When gotchas collect around one cause, fix the cause in the tool and delete them.
