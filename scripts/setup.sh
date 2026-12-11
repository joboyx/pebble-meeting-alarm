#!/usr/bin/env bash
# Bootstrap for a fresh clone or worktree: installs pebble-tool (through uv) and the
# Pebble SDK when they are missing, then runs the read-only doctor. Safe to run again.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"

if ! command -v uv >/dev/null; then
  echo "setup: uv is missing; install it: https://docs.astral.sh/uv/getting-started/installation/" >&2
  exit 1
fi

if ! command -v pebble >/dev/null; then
  echo "setup: installing pebble-tool"
  uv tool install pebble-tool
  if ! command -v pebble >/dev/null; then
    echo "setup: pebble-tool is installed but not on PATH; add $(uv tool dir --bin) to PATH" >&2
    exit 1
  fi
fi

case "$(pebble --version 2>&1 | head -1)" in
  *"active SDK: v"*) ;;
  *)
    echo "setup: installing the Pebble SDK"
    pebble sdk install latest
    ;;
esac

exec "$root/scripts/doctor.sh"
