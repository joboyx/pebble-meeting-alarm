#!/usr/bin/env bash
# Turn commit subjects (stdin, one per line) into release notes for the people
# who use the app. GitHub Releases and the Pebble App Store show them.
#
# - A `feat` or `fix` commit becomes one line: its description, with a capital
#   first letter.
# - Commits that do not change the app are left out: every other type, and the
#   scopes ci, docs, publish, release, store and verify.
# - With nothing left, one line says that the app did not change.
#
# Usage: git log --no-merges --pretty=%s <range> | scripts/release-notes.sh
set -euo pipefail

awk '
  match($0, /^(feat|fix)(\([^)]*\))?!?: /) {
    head = substr($0, 1, RLENGTH)
    if (head ~ /\((ci|docs|publish|release|store|verify)\)/) next
    text = substr($0, RLENGTH + 1)
    print "- " toupper(substr(text, 1, 1)) substr(text, 2)
    n++
  }
  END { if (!n) print "Maintenance release: no change in the app." }
'
