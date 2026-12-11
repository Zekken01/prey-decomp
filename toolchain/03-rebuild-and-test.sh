#!/bin/bash
# Usage (as root in the WSL distro): 03-rebuild-and-test.sh <apple-build-number> [clean]
# Runs 02-build.sh with a log, shows errors, then runs the smoke test.
set -uo pipefail
VER="${1:?apple build number}"
HERE="$(cd "$(dirname "$0")" && pwd)"
LOG=/opt/build/build-$VER.log
[ "${2:-}" = "clean" ] && rm -rf "/opt/build/gcc-$VER"
mkdir -p /opt/build
bash "$HERE/02-build.sh" "$VER" > "$LOG" 2>&1
echo "build exit=$?"
grep -n -E '(\*\*\*|: error|Error [0-9])' "$LOG" | grep -v 'not supported in the following' | tail -15
ls -l "/opt/build/gcc-$VER/gcc/cc1plus" "/opt/build/gcc-$VER/gcc/cc1" 2>&1
if [ -x "/opt/build/gcc-$VER/gcc/cc1plus" ]; then
    bash "$HERE/smoke/run.sh" "$VER"
fi
