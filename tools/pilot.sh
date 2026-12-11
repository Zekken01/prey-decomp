#!/bin/bash
# Usage (inside the WSL distro): pilot.sh <path under src/game> <out name> [flags...]
# Compiles one Prey SDK file as game code and reports errors.
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/src/game"
REL="$1"; NAME="$2"; shift 2
mkdir -p "$ROOT/build/pilot"
cd "$SRC"
"$ROOT/toolchain/cc.sh" "$REL" "$ROOT/build/pilot/$NAME.s" -DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG ${PILOT_SDK:+-D_D3SDK} \
    -I"$SRC/game" -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers "$@" 2> "$ROOT/build/pilot/$NAME.err"
echo "exit=$? errors=$(grep -c 'error' "$ROOT/build/pilot/$NAME.err") warnings=$(grep -c 'warning' "$ROOT/build/pilot/$NAME.err")"
grep 'error' "$ROOT/build/pilot/$NAME.err" | head -${PILOT_LINES:-15}
[ -f "$ROOT/build/pilot/$NAME.s" ] && grep -c '^__Z' "$ROOT/build/pilot/$NAME.s"
