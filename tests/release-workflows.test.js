'use strict';

/*
 * Guard for the release chain: ci.yml runs the gate on pull requests and on
 * main; its `release` job calls release.yml only after the checks passed on a
 * main push, and only while that commit is still the tip of main. These tests
 * fail when a check job leaves the gate, when a check job sets
 * continue-on-error, or when release.yml gets a trigger of its own.
 */

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const WORKFLOWS = path.join(__dirname, '..', '.github', 'workflows');
const CI_YML = fs.readFileSync(path.join(WORKFLOWS, 'ci.yml'), 'utf8');
const RELEASE_YML = fs.readFileSync(path.join(WORKFLOWS, 'release.yml'), 'utf8');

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

const ciJobs = jobs(CI_YML);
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

test('ci.yml and release.yml are the only workflows, so no push or tag starts a release', () => {
  assert.deepEqual(fs.readdirSync(WORKFLOWS).sort(), ['ci.yml', 'release.yml']);
});
