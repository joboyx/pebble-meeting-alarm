# Store listing

Assets and setup for the Meeting Alarm listing in the [Pebble App Store](https://apps.repebble.com/). Category: Tools & Utilities.

## Files

| File | What it is | Size |
| ---- | ---------- | ---- |
| `description.txt` | Store description text. | 1288 bytes |
| `icon-small-80.png` | Small store icon. | 80 × 80 px |
| `icon-large-144.png` | Large store icon. | 144 × 144 px |
| `banner-720x320.png` | Store banner. | 720 × 320 px |
| `emery_1-main.png` | Screenshot: the alarm list with the sync status line. | 200 × 228 px |
| `emery_2-alarm.png` | Screenshot: the test alarm screen. | 200 × 228 px |
| `emery_3-vibrations.png` | Screenshot: the Vibrations screen. | 200 × 228 px |
| `emery_4-glance.png` | Screenshot: the launcher with the app icon and the glance that counts down to the next meeting. | 200 × 228 px |
| `emery_5-off.png` | Screenshot: the screen when alarms are off. | 200 × 228 px |
| `gabbro_1-main.png` | Pebble Round 2 screenshot: the alarm list. | 260 × 260 px |
| `gabbro_2-alarm.png` | Pebble Round 2 screenshot: the test alarm screen. | 260 × 260 px |
| `gabbro_3-vibrations.png` | Pebble Round 2 screenshot: the Vibrations screen. | 260 × 260 px |
| `src/icon.svg` | Source of the two store icons. | 144 × 144 viewBox |
| `src/launcher.svg` | Source of the watch launcher icon `resources/images/launcher-icon-25.png`. | 25 × 25 viewBox |
| `src/banner.html` | Source of the banner: open it in a browser at 720 × 320 and take a screenshot. | 720 × 320 px |
| `src/banner-screen.png` | Main screen from the `emery` emulator, shown in the banner's watch. | 200 × 228 px |

The screenshots come from the emulator of the platform in their name: `emery` (Pebble Time 2) or `gabbro` (Pebble Round 2). The meetings in them are the SDK's emulator sample data.

To replace the icon, replace every file that shows it: `src/icon.svg`, `icon-small-80.png`, `icon-large-144.png`, `banner-720x320.png` (from `src/banner.html`), `src/launcher.svg`, `resources/images/launcher-icon-25.png` and `emery_4-glance.png` (the launcher shows the icon). The watch launcher draws the launcher icon as a gray shape, so the icon must read as a one-color silhouette at 25 px.

## Publish from CI

The workflow `.github/workflows/publish.yml` uploads one GitHub Release to the store. After each release, the `publish` job in `.github/workflows/release.yml` starts it on `main` for the new version. That job is off by default: it runs only when the release job made a release and the repository variable `PEBBLE_PUBLISH` is `true`.

The upload runs in its own top-level workflow, as in the store's example. Uploads from a job of the called `release.yml` got HTTP 401, with `ci.yml` and `release.yml` both registered.

The workflow follows the store's documented GitHub Actions workflow (developer dashboard, **Settings → Workflow setup**):

1. Downloads `meeting-alarm.pbw` and the release notes from the GitHub Release, so the store and GitHub ship the same build.
2. Asks GitHub for an OIDC ID token with the store API (`https://appstore-api.repebble.com`) as its audience, and prints the token's claims `repository`, `ref`, `workflow_ref`, `job_workflow_ref`, `event_name` and `aud` (never the token).
3. Sends the token as the bearer token in a `POST` to `/api/dashboard/apps/<app id>/releases` with the form fields `version`, `releaseNotes`, `isPublished=true` and `pbwFile`.

Only `publish.yml` has `id-token: write`. The repository stores no secret. Because the job can get a store token, it checks out no code and installs no build dependency.

`pebble publish` does not work with the OIDC token: it first calls `/api/v1/developer/me`, which answers 401.

The workflow uploads releases of the app that already exists in the store, by its app id. It never creates a store app. It uploads no screenshots, icons, banner or description: change them in the developer dashboard.

When the upload fails, the GitHub Release stays. Fix the cause, then upload that release again:

```bash
gh workflow run publish.yml --ref main -f version=<X.Y.Z>
```

## One-time setup (maintainer)

Do these steps once, in this order.

1. Sign in at <https://developer.repebble.com/dashboard> with GitHub.
2. Upload the first release by hand in the dashboard as **Unlisted**: the `meeting-alarm.pbw` of the latest GitHub Release, `description.txt`, the two icons, the banner, the screenshots of each platform, category Tools & Utilities, developer name `joboyx` and the source URL `https://github.com/joboyx/pebble-meeting-alarm`. Do not use `pebble publish` for this first upload: it creates the app visible and published.
3. Install the Unlisted release from the store on a watch and check it. Then, in the dashboard, change the listing from Unlisted to Listed. CI uploads never change the listing.
4. In the dashboard, open **Settings → Publish from GitHub Actions** and register repository `joboyx/pebble-meeting-alarm`, workflow file `publish.yml`, branch `main`. The store accepts only runs of that workflow file on that branch. The upload runs only in `publish.yml`, so entries for `ci.yml` or `release.yml` are not needed.
5. Set the repository variable: **Settings → Secrets and variables → Actions → Variables**, name `PEBBLE_PUBLISH`, value `true`.
6. Check the first CI upload: after the next merge to `main`, read the log of the `publish` run (workflow `publish`) and the store page.

To stop store uploads, delete the variable or set it to `false`.
