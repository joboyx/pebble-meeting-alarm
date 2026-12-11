'use strict';

/*
 * Behavior tests for scripts/tag-release.sh against a temporary bare origin.
 * Git reads an empty global config and no system config, so the host git
 * config is never used or changed.
 */

const test = require('node:test');
const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const REPO_ROOT = path.join(__dirname, '..');
const BOT = 'github-actions[bot]';

/**
 * Makes a bare `origin` and a clone `work` on `main`, with package.json at
 * `version` and the tag script committed and pushed.
 *
 * @param {import('node:test').TestContext} t Removes the folder after the test.
 * @param {string} version The package.json version of the first commit.
 * @returns {object} Helpers that run git, the script and commits in `work`.
 */
function makeRepo(t, version) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'meeting-alarm-tag-'));
  t.after(() => fs.rmSync(dir, { recursive: true, force: true }));
  const globalConfig = path.join(dir, 'gitconfig');
  fs.writeFileSync(globalConfig, '');
  const env = { ...process.env, GIT_CONFIG_GLOBAL: globalConfig, GIT_CONFIG_NOSYSTEM: '1' };
  for (const name of ['GIT_AUTHOR_NAME', 'GIT_AUTHOR_EMAIL', 'GIT_COMMITTER_NAME',
    'GIT_COMMITTER_EMAIL', 'GIT_DIR', 'GIT_WORK_TREE']) {
    delete env[name];
  }
  // The test's own commits name a test author; the script's commit and tag must not inherit it.
  const authorEnv = {
    ...env,
    GIT_AUTHOR_NAME: 'Test',
    GIT_AUTHOR_EMAIL: 'test@example.com',
    GIT_COMMITTER_NAME: 'Test',
    GIT_COMMITTER_EMAIL: 'test@example.com'
  };
  const origin = path.join(dir, 'origin.git');
  const work = path.join(dir, 'work');

  const git = (cwd, ...args) => {
    const result = spawnSync('git', args, { cwd, env: authorEnv, encoding: 'utf8' });
    if (result.status !== 0) throw new Error(`git ${args.join(' ')}: ${result.stderr}`);
    return result.stdout.trim();
  };
  const writePackage = (v) => fs.writeFileSync(path.join(work, 'package.json'),
    `${JSON.stringify({ name: 'demo', version: v }, null, 2)}\n`);

  git(dir, 'init', '-q', '--bare', '-b', 'main', origin);
  git(dir, 'init', '-q', '-b', 'main', work);
  fs.mkdirSync(path.join(work, 'scripts'));
  fs.copyFileSync(path.join(REPO_ROOT, 'scripts', 'tag-release.sh'),
    path.join(work, 'scripts', 'tag-release.sh'));
  writePackage(version);
  git(work, 'add', '.');
  git(work, 'commit', '-q', '-m', 'feat: first');
  git(work, 'remote', 'add', 'origin', origin);
  git(work, 'push', '-q', 'origin', 'main');

  return {
    git: (...args) => git(work, ...args),
    tagRelease: (...args) =>
      spawnSync('bash', ['scripts/tag-release.sh', ...args], { cwd: work, env, encoding: 'utf8' }),
    commit: (subject) => {
      fs.writeFileSync(path.join(work, 'change.txt'), `${subject}\n`);
      git(work, 'add', 'change.txt');
      git(work, 'commit', '-q', '-m', subject);
    },
    packageVersion: () => JSON.parse(fs.readFileSync(path.join(work, 'package.json'), 'utf8')).version,
    remoteTags: () => git(origin, 'tag', '--list')
  };
}

test('tags the package.json version on the first run, as the bot, with no commit and no push', (t) => {
  const r = makeRepo(t, '1.0.0');
  const head = r.git('rev-parse', 'HEAD');

  const result = r.tagRelease();

  assert.equal(result.status, 0, result.stderr);
  assert.equal(result.stdout, '1.0.0\n');
  assert.equal(r.git('rev-parse', 'HEAD'), head);
  assert.equal(r.git('rev-parse', 'v1.0.0^{commit}'), head);
  assert.equal(r.git('tag', '-l', '--format=%(taggername)|%(contents:subject)', 'v1.0.0'),
    `${BOT}|v1.0.0`);
  assert.equal(r.remoteTags(), '');
});

test('bumps the minor past every taken tag in a chore(release) commit of package.json', (t) => {
  const r = makeRepo(t, '1.0.0');
  assert.equal(r.tagRelease().stdout, '1.0.0\n');
  r.commit('feat: second');
  assert.equal(r.tagRelease().stdout, '1.1.0\n');
  r.commit('fix: third');

  const result = r.tagRelease();

  assert.equal(result.stdout, '1.2.0\n');
  assert.equal(r.packageVersion(), '1.2.0');
  assert.equal(r.git('log', '-1', '--pretty=%an|%s'), `${BOT}|chore(release): v1.2.0`);
  assert.equal(r.git('show', '--name-only', '--pretty=', 'HEAD'), 'package.json');
  assert.equal(r.git('rev-parse', 'v1.2.0^{commit}'), r.git('rev-parse', 'HEAD'));
});

test('skips a tag that is taken only on origin', (t) => {
  const r = makeRepo(t, '1.0.0');
  r.git('checkout', '-q', '-b', 'side');
  r.commit('feat: side');
  r.git('tag', '-a', 'v1.0.0', '-m', 'v1.0.0');
  r.git('push', '-q', 'origin', 'v1.0.0');
  r.git('checkout', '-q', 'main');
  r.git('branch', '-q', '-D', 'side');
  r.git('tag', '-d', 'v1.0.0');

  const result = r.tagRelease();

  assert.equal(result.stdout, '1.1.0\n');
  assert.match(result.stderr, /tag v1\.0\.0 is taken/);
});

test('releases nothing for a chore(release) HEAD or an already tagged HEAD', (t) => {
  const r = makeRepo(t, '1.0.0');
  assert.equal(r.tagRelease().stdout, '1.0.0\n');

  const tagged = r.tagRelease();
  r.commit('chore(release): v1.1.0');
  const releaseCommit = r.tagRelease();

  assert.deepEqual([tagged.status, tagged.stdout], [0, '']);
  assert.deepEqual([releaseCommit.status, releaseCommit.stdout], [0, '']);
  assert.equal(r.git('tag', '--list'), 'v1.0.0');
});

test('refuses a version with a patch, which the watch would drop', (t) => {
  const r = makeRepo(t, '1.0.1');

  const result = r.tagRelease();

  assert.equal(result.status, 1);
  assert.match(result.stderr, /package\.json version is not X\.Y\.0/);
  assert.equal(r.git('tag', '--list'), '');
});
