#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/sanyo"; rmdir "$tmp"' EXIT
CXXFLAGS="${CXXFLAGS:-} -DSANYO_SMOKE" SANYO_OUTPUT="$tmp/sanyo" ./m.sh
"$tmp/sanyo"
echo "Sanyo SDL smoke test passed."
