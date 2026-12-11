'use strict';

/*
 * Guard for the release chain: ci.yml runs the gate on pull requests and on
 * main; its `release` job calls release.yml only after the checks passed on a
 * main push, and only while that commit is still the tip of main. These tests
 * fail when a check job leaves the gate, when a check job sets
 * continue-on-error, when release.yml gets a trigger of its own, or when the
 * release push loses the deploy key that the main ruleset lets through.
 * They also guard the store upload: release.yml only starts publish.yml, a
 * top-level workflow, and only publish.yml can mint a store token.
 */

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const WORKFLOWS = path.join(__dirname, '..', '.github', 'workflows');
const CI_YML = fs.readFileSync(path.join(WORKFLOWS, 'ci.yml'), 'utf8');
const RELEASE_YML = fs.readFileSync(path.join(WORKFLOWS, 'release.yml'), 'utf8');
const PUBLISH_YML = fs.readFileSync(path.join(WORKFLOWS, 'publish.yml'), 'utf8');

// Jobs of ci.yml that are not checks: the gate and the release call.
const RELEASE_JOBS = ['release-gate', 'release'];

/**
 * Reads the top-level `jobs:` entries of a workflow. A job starts at a
 * two-space `<name>:` line under `jobs:` and runs to the next one. Comment
 * lines are left out, so comment text never counts as a setting.
 *
 * @param {string} workflow The workflow YAML text.
 * @returns {Map<string, string>} Job name → job body, in file order.
 */
function jobs(workflow) {
  const out = new Map();
  let inJobs = false;
  let current;
  for (const line of workflow.split('\n')) {
    if (line.trim().startsWith('#')) continue;
    if (line !== '' && !line.startsWith(' ')) {
      inJobs = line === 'jobs:';
      current = undefined;
      continue;
    }
    if (!inJobs) continue;
    const name = /^ {2}([^\s#][^:]*):$/.exec(line);
    if (name) {
      current = name[1];
      out.set(current, '');
    } else if (current !== undefined) {
      out.set(current, `${out.get(current)}${line}\n`);
    }
  }
  return out;
}

/**
 * Reads the job names of a job's `needs:` line, list or single name.
 *
 * @param {string} body The job body.
 * @returns {string[]} The job names.
 */
function needs(body) {
  const line = /^\s*needs:\s*(.+)$/m.exec(body);
  assert.ok(line, 'job must declare needs');
  return line[1].replace(/^\[/, '').replace(/\]$/, '').split(',').map((n) => n.trim()).filter(Boolean);
}

/**
 * Reads the trimmed, non-comment lines of a top-level `<key>:` block.
 *
 * @param {string} workflow The workflow YAML text.
 * @param {string} key The top-level key.
 * @returns {string[]} The lines.
 */
function topLevelBlock(workflow, key) {
  const lines = workflow.split('\n');
  const start = lines.indexOf(`${key}:`);
  if (start === -1) return [];
  const block = [];
  for (const line of lines.slice(start + 1)) {
    if (line !== '' && !line.startsWith(' ')) break;
    const trimmed = line.trim();
    if (trimmed !== '' && !trimmed.startsWith('#')) block.push(trimmed);
  }
  return block;
}

/**
 * Reads the trimmed lines of a job's `permissions:` block.
 *
 * @param {string} body The job body.
 * @returns {string[]} The permission lines, for example `contents: read`.
 */
function jobPermissions(body) {
  const lines = body.split('\n');
  const start = lines.findIndex((line) => /^ {4}permissions:$/.test(line));
  assert.notEqual(start, -1, 'job must declare permissions');
  const block = [];
  for (const line of lines.slice(start + 1)) {
    if (!line.startsWith('      ')) break;
    block.push(line.trim());
  }
  return block;
}

const ciJobs = jobs(CI_YML);
const releaseJobs = jobs(RELEASE_YML);
const publishJobs = jobs(PUBLISH_YML);
const checkJobs = [...ciJobs.keys()].filter((name) => !RELEASE_JOBS.includes(name));

test('ci.yml runs the repo gate in its checks job', () => {
  assert.deepEqual(checkJobs, ['tested', 'checks']);
  assert.match(ciJobs.get('checks'), /run: npm run check$/m);
});

test('ci.yml gates the release on every check job, none of which may pass on a failure', () => {
  assert.deepEqual(needs(ciJobs.get('release-gate')).sort(), [...checkJobs].sort());
  for (const name of checkJobs) {
    assert.deepEqual([name, ciJobs.get(name).includes('continue-on-error:')], [name, false]);
  }
});

test('ci.yml runs the gate only for a main push that is still the tip of main', () => {
  const gate = ciJobs.get('release-gate');

  assert.match(gate, /github\.event_name == 'push' && github\.ref == 'refs\/heads\/main'/);
  assert.ok(gate.includes('"$tip" == "$GITHUB_SHA"'));
  assert.ok(!gate.includes('contents: write'));
});

test('ci.yml calls release.yml only from the gated release job', () => {
  const release = ciJobs.get('release');

  assert.deepEqual(needs(release), ['release-gate']);
  assert.ok(release.includes("needs.release-gate.outputs.current == 'true'"));
  assert.ok(release.includes('uses: ./.github/workflows/release.yml'));
});

test('ci.yml defaults to a read-only token and every job has a timeout', () => {
  assert.deepEqual(topLevelBlock(CI_YML, 'permissions'), ['contents: read']);
  for (const [name, body] of ciJobs) {
    const timed = body.includes('uses: ./.github/workflows/') ? RELEASE_YML : body;
    assert.deepEqual([name, timed.includes('timeout-minutes:')], [name, true]);
  }
});

test('ci.yml counts a green run of a release commit parent for the docs-only skip of main', () => {
  const tested = ciJobs.get('tested');
  const tagRelease = fs.readFileSync(path.join(__dirname, '..', 'scripts', 'tag-release.sh'), 'utf8');

  // The release commit that tag-release.sh makes is the subject the fallback looks for.
  assert.ok(tagRelease.includes('commit -m "chore(release): v${version}"'));
  assert.ok(tested.includes('select(.commit.message | startswith("chore(release):")) | .parents[0].sha'));
  assert.match(tested, /green_run "\$release"; then\n\s*.*\n\s*before_green=true/);
});

test('ci.yml passes the release secrets to the called release.yml', () => {
  // Without `inherit` the called job reads an empty RELEASE_DEPLOY_KEY, and
  // the main ruleset refuses its push (GH013).
  assert.match(ciJobs.get('release'), /^ {4}secrets: inherit$/m);
});

test('release.yml pushes with the release deploy key from the main-only release environment', () => {
  const release = releaseJobs.get('release');

  assert.match(release, /^ {4}environment: release$/m);
  assert.match(release, /^ {10}ssh-key: \$\{\{ secrets\.RELEASE_DEPLOY_KEY \}\}$/m);
  // The push is the persisted checkout credential: no other remote or token.
  assert.ok(release.includes('run: git push --atomic origin HEAD:main "v${VERSION}"'));
  // Only the job that pushes gets the key.
  assert.ok(!releaseJobs.get('publish').includes('RELEASE_DEPLOY_KEY'));
  assert.ok(!PUBLISH_YML.includes('RELEASE_DEPLOY_KEY'));
});

test('release.yml has no trigger of its own', () => {
  assert.deepEqual(topLevelBlock(RELEASE_YML, 'on'), ['workflow_call:']);
});

test('release.yml pushes only after the .pbw check, then publishes meeting-alarm.pbw', () => {
  const order = [
    'version=$(bash scripts/tag-release.sh)',
    'pebble build',
    'name: Check the .pbw',
    'git push --atomic origin HEAD:main',
    'gh release create "v${VERSION}" dist-release/meeting-alarm.pbw'
  ];
  const at = order.map((step) => RELEASE_YML.indexOf(step));

  assert.ok(!at.includes(-1), `missing step: ${order[at.indexOf(-1)]}`);
  assert.deepEqual([...at].sort((a, b) => a - b), at);
  assert.ok(!RELEASE_YML.includes('--draft'));
});

test('release.yml publishes to the store only after a release and only when PEBBLE_PUBLISH is true', () => {
  const publish = releaseJobs.get('publish');

  assert.deepEqual([...releaseJobs.keys()], ['release', 'publish']);
  assert.deepEqual(needs(publish), ['release']);
  assert.match(publish, /^ {4}if: needs\.release\.outputs\.version != '' && vars\.PEBBLE_PUBLISH == 'true'$/m);
  assert.match(releaseJobs.get('release'), /^ {6}version: \$\{\{ steps\.tag\.outputs\.version \}\}$/m);
});

test('release.yml starts publish.yml on main for the new version and uploads nothing itself', () => {
  const publish = releaseJobs.get('publish');

  assert.match(publish, /^ {6}VERSION: \$\{\{ needs\.release\.outputs\.version \}\}$/m);
  assert.ok(publish.includes('run: gh workflow run publish.yml -R "$GITHUB_REPOSITORY" --ref main -f "version=${VERSION}"'));
  // The store token and the upload live only in publish.yml.
  assert.ok(!RELEASE_YML.includes('appstore-api.repebble.com'));
  assert.ok(!RELEASE_YML.includes('ACTIONS_ID_TOKEN_REQUEST'));
});

test('publish.yml starts only by hand or by dispatch, with a required version', () => {
  assert.deepEqual(topLevelBlock(PUBLISH_YML, 'on'), [
    'workflow_dispatch:',
    'inputs:',
    'version:',
    'description: Version of the GitHub Release to upload, without the v (for example 1.7.0)',
    'required: true',
    'type: string'
  ]);
  assert.deepEqual([...publishJobs.keys()], ['publish']);
  // The input reaches the shell only as an environment variable.
  assert.match(publishJobs.get('publish'), /^ {6}VERSION: \$\{\{ inputs\.version \}\}$/m);
  assert.equal(PUBLISH_YML.match(/inputs\.version/g).length, 1);
});

test('only the publish.yml job can mint a store token; the release chain gets only what it needs', () => {
  // No default token for publish.yml: its one job sets its own.
  assert.match(PUBLISH_YML, /^permissions: \{\}$/m);
  assert.deepEqual(jobPermissions(publishJobs.get('publish')), ['contents: read', 'id-token: write']);
  assert.deepEqual(jobPermissions(releaseJobs.get('publish')), ['actions: write']);
  assert.deepEqual(jobPermissions(releaseJobs.get('release')), ['contents: write']);
  // A called job never gets more than its caller job: the caller grants both.
  assert.deepEqual(jobPermissions(ciJobs.get('release')), ['actions: write', 'contents: write']);
  assert.ok(!CI_YML.includes('id-token:'));
  assert.ok(!RELEASE_YML.includes('id-token:'));
  assert.match(publishJobs.get('publish'), /^ {4}timeout-minutes: \d+$/m);
});

test('the store publish job uploads the released .pbw of this repo to the one existing store app', () => {
  const publish = publishJobs.get('publish');
  const storeUrls = publish.match(/https:\/\/appstore-api\.repebble\.com\S*/g);

  assert.ok(publish.includes('gh release download "v${VERSION}" -R "$GITHUB_REPOSITORY" --pattern meeting-alarm.pbw'));
  // The only store call is the release upload of this app: no app create
  // (POST /api/dashboard/apps) and no pebble-tool preflight (/api/v1/...).
  assert.deepEqual(storeUrls, [
    'https://appstore-api.repebble.com"',
    'https://appstore-api.repebble.com/api/dashboard/apps/f74688c58490416e8a3b8630/releases)'
  ]);
  assert.ok(!publish.includes('pebble publish'));
});

test('the store publish job sends the bearer token from a GitHub OIDC token for the store audience, masked first', () => {
  const publish = publishJobs.get('publish');
  const mint = publish.indexOf('"$ACTIONS_ID_TOKEN_REQUEST_URL&audience=https://appstore-api.repebble.com" | jq -r .value)');
  const mask = publish.indexOf('echo "::add-mask::${token}"');
  const use = publish.indexOf('-H "Authorization: Bearer ${token}"');

  assert.ok(mint !== -1 && mask !== -1 && use !== -1, 'mint, mask and use of the store token');
  assert.ok(mint < mask && mask < use, 'the token is masked before its first use');
  // No stored store secret: the job uses only its own GITHUB_TOKEN.
  assert.equal(PUBLISH_YML.match(/secrets\./g), null);
  assert.match(publish, /^ {6}GH_TOKEN: \$\{\{ github\.token \}\}$/m);
});

test('the store publish job prints the token claims, never the token', () => {
  const publish = publishJobs.get('publish');
  const mask = publish.indexOf('echo "::add-mask::${token}"');
  const claims = publish.indexOf("| jq '{repository, ref, workflow_ref, job_workflow_ref, event_name, aud}'");
  const use = publish.indexOf('-H "Authorization: Bearer ${token}"');

  assert.ok(mask < claims && claims < use, 'claims print after the mask and before the upload');
  // Only the payload, the middle part of the JWT, is decoded.
  assert.ok(publish.includes(`payload=$(printf '%s' "$token" | cut -d. -f2 | tr '_-' '/+')`));
  assert.ok(publish.includes(`printf '%s' "$payload" | base64 -d \\`));
  // Every use of the token: mask, payload cut, bearer header. None prints it.
  const uses = publish.split('\n').filter((line) => /\$\{?token\b/.test(line)).map((line) => line.trim());
  assert.deepEqual(uses, [
    'echo "::add-mask::${token}"',
    `payload=$(printf '%s' "$token" | cut -d. -f2 | tr '_-' '/+')`,
    '-H "Authorization: Bearer ${token}" \\'
  ]);
});

test('the store publish job sends text fields with --form-string and only the .pbw as a file', () => {
  const publish = publishJobs.get('publish');

  assert.ok(publish.includes('--form-string "version=${VERSION}"'));
  assert.ok(publish.includes('--form-string "releaseNotes=$(cat "$RUNNER_TEMP/store/release-notes.md")"'));
  assert.ok(publish.includes('--form-string isPublished=true'));
  // Screenshots, icons and listing text live in the developer dashboard.
  assert.deepEqual(publish.match(/ -F \S+/g), [' -F "pbwFile=@${RUNNER_TEMP}/store/meeting-alarm.pbw"']);
  assert.ok(!publish.includes('docs/store/'));
});

test('the store publish job fails on a non-2xx upload response and shows its status and body', () => {
  const publish = publishJobs.get('publish');

  assert.ok(publish.includes("-w '%{http_code}'"));
  assert.ok(publish.includes('echo "HTTP ${status}"'));
  assert.ok(publish.includes('cat "$RUNNER_TEMP/store/response.json"'));
  assert.match(publish, /^\s*\[\[ "\$status" == 2\?\? \]\]$/m);
});

test('the store publish job, which can mint a store token, runs no checkout, no action and no SDK', () => {
  // The store's advice: build in a job without id-token, so no dependency
  // can mint a store token. The publish job runs only its own shell steps.
  assert.ok(!/^\s*(- )?uses:/m.test(PUBLISH_YML));
  assert.ok(!/pebble-sdk|setup-node|npm |pip |uv /.test(PUBLISH_YML));
  // The release.yml job that starts it runs no action either.
  assert.ok(!/^\s*(- )?uses:/m.test(releaseJobs.get('publish')));
});

test('ci.yml, publish.yml and release.yml are the only workflows, so no push or tag starts a release or an upload', () => {
  assert.deepEqual(fs.readdirSync(WORKFLOWS).sort(), ['ci.yml', 'publish.yml', 'release.yml']);
});
