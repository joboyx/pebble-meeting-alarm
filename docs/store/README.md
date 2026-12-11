# Store listing

Assets and setup for the Meeting Alarm listing in the [Pebble App Store](https://apps.repebble.com/). Category: Tools & Utilities.

## Files

| File | What it is | Size |
| ---- | ---------- | ---- |
| `description.txt` | Store description text. | 1168 bytes |
| `icon-small-80.png` | Small store icon. | 80 × 80 px |
| `icon-large-144.png` | Large store icon. | 144 × 144 px |
| `banner-720x320.png` | Store banner. | 720 × 320 px |
| `emery_1-main.png` | Screenshot: the alarm list with the sync status line. | 200 × 228 px |
| `emery_2-alarm.png` | Screenshot: the test alarm screen. | 200 × 228 px |
| `emery_3-vibrations.png` | Screenshot: the Vibrations screen. | 200 × 228 px |
| `emery_4-glance.png` | Screenshot: the launcher with the app icon and the glance that counts down to the next meeting. | 200 × 228 px |
| `emery_5-off.png` | Screenshot: the screen when alarms are off. | 200 × 228 px |
| `src/icon.svg` | Source of the two store icons. | 144 × 144 viewBox |
| `src/launcher.svg` | Source of the watch launcher icon `resources/images/launcher-icon-25.png`. | 25 × 25 viewBox |
| `src/banner.html` | Source of the banner: open it in a browser at 720 × 320 and take a screenshot. | 720 × 320 px |
| `src/banner-screen.png` | Main screen from the `emery` emulator, shown in the banner's watch. | 200 × 228 px |

The screenshots come from the `emery` emulator. The meetings in them are the SDK's emulator sample data.

`pebble publish` reads the platform of a screenshot from its file name, up to the first `_`. Keep the `emery_` prefix.

To replace the icon, replace every file that shows it: `src/icon.svg`, `icon-small-80.png`, `icon-large-144.png`, `banner-720x320.png` (from `src/banner.html`), `src/launcher.svg`, `resources/images/launcher-icon-25.png` and `emery_4-glance.png` (the launcher shows the icon). The watch launcher draws the launcher icon as a gray shape, so the icon must read as a one-color silhouette at 25 px.

## Publish from CI

The `publish` job in `.github/workflows/release.yml` uploads each new release to the store. It is off by default. It runs only when the release job made a release and the repository variable `PEBBLE_PUBLISH` is `true`.

The job:

1. Checks out the release tag and installs `pebble-tool`.
2. Downloads `meeting-alarm.pbw` from the GitHub Release, so the store and GitHub ship the same build.
3. Runs `pebble publish --non-interactive --is-published --pbw <file> --release-notes <notes> --screenshots docs/store/emery_*.png --replace-screenshots`.

Auth uses GitHub OIDC. `pebble publish` asks GitHub for an ID token with the store API (`https://appstore-api.repebble.com`) as its audience, and sends it as the bearer token. The job needs `id-token: write`. The repository stores no secret.

The job uploads releases of an app that already exists in the store. With no store app for the app UUID, it fails, because a new app needs `--description`. The icons and the banner are not uploaded by CI. Change them in the developer dashboard.

When the job fails, the GitHub Release stays. Fix the cause, then re-run the failed `publish` job.

## One-time setup (maintainer)

Do these steps once, in this order.

1. Sign in at <https://developer.repebble.com/dashboard> with GitHub.
2. Upload the first release by hand in the dashboard as **Unlisted**: the `meeting-alarm.pbw` of the latest GitHub Release, `description.txt`, the two icons, the banner, the five screenshots, category Tools & Utilities, developer name `joboyx` and the source URL `https://github.com/joboyx/pebble-meeting-alarm`. Do not use `pebble publish` for this first upload: it creates the app visible and published.
3. Install the Unlisted release from the store on a watch and check it. Then, in the dashboard, change the listing from Unlisted to Listed. CI uploads never change the listing.
4. In the dashboard, register a trusted publisher for the app: repository `joboyx/pebble-meeting-alarm`, workflow file `ci.yml`, branch `main`. The run starts in `ci.yml`, and `ci.yml` calls `release.yml`, which runs the `publish` job. If the store refuses the token with `ci.yml`, register `release.yml` instead. The store's matching rule for this token is not documented; the first CI upload (step 6) shows whether it works.
5. Set the repository variable: **Settings → Secrets and variables → Actions → Variables**, name `PEBBLE_PUBLISH`, value `true`.
6. Check the first CI upload: after the next merge to `main`, read the `publish` job log and the store page.

To stop store uploads, delete the variable or set it to `false`.
