#!/usr/bin/env bash
# shellcheck disable=SC2015 # `test && ok || bad` is safe: ok() only prints.
# Read-only check that this checkout can run the gate (`npm run check`) and the emulator.
# Each failed line names its fix. Exit 0 when every check is ok, 1 otherwise.
set -uo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
fail=0
ok() { printf '  ok    %s\n' "$1"; }
bad() { printf '  FAIL  %s -> %s\n' "$1" "$2"; fail=1; }

command -v uv >/dev/null && ok "uv ($(uv --version))" \
  || bad "uv" "install uv: https://docs.astral.sh/uv/getting-started/installation/"

if command -v pebble >/dev/null; then
  version="$(pebble --version 2>&1 | head -1)"
  ok "pebble-tool ($version)"
  case "$version" in
    *"active SDK: v"*) ok "Pebble SDK active" ;;
    *) bad "Pebble SDK active" "pebble sdk install latest (or scripts/setup.sh)" ;;
  esac
else
  bad "pebble-tool" "scripts/setup.sh (uv tool install pebble-tool); if it is installed, add \$(uv tool dir --bin) to PATH"
  bad "Pebble SDK active" "needs pebble-tool first"
fi

if command -v node >/dev/null; then
  major="$(node --version | sed 's/^v//; s/\..*//')"
  [ "$major" -ge 18 ] && ok "node $(node --version) (node --test)" || bad "node $(node --version)" "install Node.js 18 or later"
else
  bad "node" "install Node.js 18 or later"
fi

command -v cc >/dev/null && ok "C compiler (host C tests)" \
  || bad "C compiler" "install Xcode command line tools (macOS) or build-essential (Linux)"

[[ -L "$root/.claude/skills" && -d "$root/.claude/skills" ]] && ok ".claude/skills link" \
  || bad ".claude/skills link" "ln -sfn ../.agents/skills $root/.claude/skills"

exit $fail
