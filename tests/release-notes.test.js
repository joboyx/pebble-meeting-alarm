'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const path = require('node:path');
const { execFileSync } = require('node:child_process');

const SCRIPT = path.join(__dirname, '..', 'scripts', 'release-notes.sh');

function notes(subjects) {
  return execFileSync('bash', [SCRIPT], { input: subjects.join('\n') + '\n', encoding: 'utf8' });
}

test('release notes list only what changes the app for its users', () => {
  assert.equal(notes([
    'fix(sync): keep an alarm that is about to ring',
    'feat: count down to the next meeting',
    'fix(publish): upload from a standalone workflow',
    'docs(store): recapture the screenshots',
    'chore(release): v1.8.0',
    'test(plan): cover late meetings'
  ]), '- Keep an alarm that is about to ring\n- Count down to the next meeting\n');
});

test('release notes say so when the app did not change', () => {
  assert.equal(notes(['fix(ci): pin the SDK', 'docs(readme): fix a link']),
    'Maintenance release: no change in the app.\n');
});
