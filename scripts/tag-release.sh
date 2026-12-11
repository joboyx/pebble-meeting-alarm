#!/usr/bin/env bash
# Tag the checked-out main commit with the next free vX.Y.0, in this clone
# only. release.yml builds and checks the .pbw, then pushes main and the tag.
#
# Usage: scripts/tag-release.sh   (from a full clone whose origin is the repository)
#
# The script prints the version on stdout and nothing else. It prints nothing
# when it skips. Progress and git output go to stderr.
#
# - Skip (exit 0) when HEAD's subject starts with `chore(release):`, or when
#   HEAD already has a `v*` tag.
# - Start from the package.json version and bump the MINOR until `v<version>`
#   is not a tag, local or on origin. The watch keeps only MAJOR.MINOR of the
#   version (each 0-255; the SDK drops the patch), so a patch bump would ship
#   two builds the watch cannot tell apart. The version must be X.Y.0. A
#   MINOR past 255 fails `pebble build` in release.yml, before any push; a
#   pull request then raises MAJOR.
# - When the version changes, write it to package.json in one
#   `chore(release): v<version>` commit by github-actions[bot].
# - Make the annotated tag `v<version>`. The caller pushes main and the tag
#   with `--atomic`: when origin refuses main (a newer merge landed first), it
#   refuses the tag too, and the run for the newer merge releases instead.
set -euo pipefail

if (($#)); then
  echo 'usage: scripts/tag-release.sh' >&2
  exit 2
fi

# Keep stdout for the chosen version.
exec 3>&1 1>&2

cd "$(git rev-parse --show-toplevel)"
git fetch --tags origin

msg=$(git log -1 --pretty=%s)
if [[ "$msg" == "chore(release):"* ]]; then
  echo "skip: HEAD is already a chore(release): commit"
  exit 0
fi

head_tags=$(git tag --points-at HEAD --list 'v*')
if [[ -n "$head_tags" ]]; then
  echo "skip: HEAD is already tagged ${head_tags//$'\n'/ }"
  exit 0
fi

current=$(node -p 'require(process.argv[1]).version' "$PWD/package.json")
if [[ ! "$current" =~ ^[0-9]+\.[0-9]+\.0$ ]]; then
  echo "package.json version is not X.Y.0 (the watch drops the patch): $current" >&2
  exit 1
fi

version="$current"
while git rev-parse -q --verify "refs/tags/v${version}" >/dev/null; do
  echo "tag v${version} is taken"
  IFS=. read -r major minor _ <<<"$version"
  version="${major}.$((minor + 1)).0"
done

# The bot identity goes on each command, so the clone's config stays as it was.
bot=(-c "user.name=github-actions[bot]" -c "user.email=41898282+github-actions[bot]@users.noreply.github.com")

if [[ "$version" != "$current" ]]; then
  npm version "$version" --no-git-tag-version >/dev/null
  # Only package.json goes in the commit; anything else staged stays staged.
  git "${bot[@]}" commit -m "chore(release): v${version}" -- package.json
fi

git "${bot[@]}" tag -a "v${version}" -m "v${version}"
echo "$version" >&3
