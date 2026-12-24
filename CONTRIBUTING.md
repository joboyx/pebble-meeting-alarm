# Contributing

Thank you for your help. Please read the [Code of Conduct](CODE_OF_CONDUCT.md) first.

## Set up

You need:

- Node.js 24 (the version in `.nvmrc`; with nvm, run `nvm use`). The repo has no npm dependencies.
- A C compiler (`cc`) and `make` for the host C tests.
- [uv](https://docs.astral.sh/uv/), which installs `pebble-tool` and the Pebble SDK.
- For the emulator: a desktop session (macOS, or Linux with a display).

```bash
git clone https://github.com/joboyx/pebble-meeting-alarm.git
cd pebble-meeting-alarm
scripts/setup.sh      # pebble-tool and the SDK through uv, then a read-only readiness check
```

`scripts/doctor.sh` repeats the readiness check without changes.

## Scripts

| Command            | What it does                                                         |
| ------------------ | -------------------------------------------------------------------- |
| `npm test`         | Runs the unit tests of the pure JS modules and the release workflows. |
| `npm run test:c`   | Compiles and runs the host C tests (`tests/c/`).                     |
| `npm run check`    | The gate: `npm test`, `npm run test:c`, then `pebble build`. CI runs the same command. |
| `pebble build`     | Builds `build/<folder name>.pbw`.                                    |

## Code layout

| Path                         | Purpose                                                                 |
| ---------------------------- | ----------------------------------------------------------------------- |
| `src/c/`                     | The watchapp in C: screens, sync, wakeups, storage, vibration patterns. |
| `src/pkjs/index.js`          | PebbleKit JS glue on the phone: calendar read, messages, settings page. |
| `src/pkjs/plan.js`, `calendar.js`, `settings.js` | Pure phone-side logic, tested in Node.     |
| `src/settings/settings.html` | The offline settings page. The build inlines `plan.js` and the patterns. |
| `docs/protocol.md`           | The watch and phone message contract and the plan rules.               |
| `tests/`                     | Node tests (`*.test.js`) and host C tests (`tests/c/`).                 |
| `docs/store/`                | Store listing assets and the publish setup.                             |

`AGENTS.md` has the full file map.

## Scope

The app does one job: you do not miss the start of a meeting. The [README](README.md#scope) says what fits and what does not. For a new feature, open an issue before you write code.

## Rules

- **ES5 on the phone.** PebbleKit JS runs in the phone app's JS engine. Keep `src/pkjs/` in ES5: `var`, `function`, CommonJS `require`. No arrow functions, `let`, `const` or template strings there.
- **Logic in pure modules.** Keep planning logic in `plan.js` and test it with literal times. `index.js` holds only Pebble API glue.
- **Both sides change together.** A change to a message key or a plan rule updates `docs/protocol.md`, the watch side, the phone side and the tests in the same pull request.
- **Made-up names only.** Tests, fixtures, docs, code comments, screenshots and commit messages use made-up data: calendars `Work`, `Home`, `Team`; meetings `Budget review`, `Team standup`; accounts `user@example.com`. Never copy a real person, employer, account or calendar entry from a phone, a log or a screenshot.

## Test

```bash
npm run check
```

Then prove the change in the running app on the emulator:

```bash
pebble install --emulator emery --logs    # Pebble Time 2
pebble install --emulator gabbro --logs   # Pebble Round 2
```

The emulator's phone side returns SDK sample calendar events. Call them emulator sample data in screenshots and reports. Run only one emulator per platform at a time: a second one writes the same flash file. Check a change to a screen on both platforms. The `meetingalarm-verify` skill in `.agents/skills/` has step-by-step recipes and a helper script that presses buttons and takes screenshots.

Some behavior shows only on a real watch: the real calendar sync, the settings page as the Pebble app opens it, touch, vibration and wakeup launches. Install on a watch with `pebble install --phone <phone-ip>` (Developer Connection on in the Pebble app).

## Pull requests

Every change goes to `main` through a pull request.

- Make a branch with the name `<type>/<short-description>`, where the type is `feat`, `fix`, `docs`, `chore` or `ci`.
- Use [Conventional Commits](https://www.conventionalcommits.org/) with a scope, for example `fix(sync): retry after a phone timeout`.
- Write the subject of a `feat` or `fix` commit for the people who use the app: it becomes the release note in the store. Commits with the scope `ci`, `docs`, `publish`, `release`, `store` or `verify`, and all other types, stay out of the notes.
- Run `npm run check` before you push.
- Describe what changed and how you tested it: the emulator steps, and the watch steps when the change needs a real watch.

## Release process

A merge to `main` is a release. Nobody tags or publishes by hand.

1. CI runs `npm run check` on the merge.
2. When the check passes and the commit is still the tip of `main`, `.github/workflows/release.yml` runs `scripts/tag-release.sh`. The script picks the version in `package.json` when its tag does not exist yet, else the next free minor version (`vX.Y.0`). The watch keeps only `MAJOR.MINOR` of a version, so every release raises the minor version. The script commits `chore(release): vX.Y.0` and tags `vX.Y.0`.
3. The workflow builds and checks the `.pbw`, pushes `main` and the tag, and publishes a GitHub Release with `meeting-alarm.pbw`. A ruleset on `main` requires a pull request and the `checks` status; only the release deploy key (secret `RELEASE_DEPLOY_KEY` of the environment `release`, which allows only `main`) can push the release commit past it.
4. When the maintainer turned store publishing on, the workflow also uploads the release to the Pebble App Store ([docs/store/README.md](docs/store/README.md)).

For a major version, set `version` to `X.0.0` in `package.json` in the pull request. The merge releases that version.
