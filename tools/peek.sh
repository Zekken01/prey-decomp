#!/bin/bash
# Usage (inside the WSL distro): peek.sh <file under src/game> <mangled symbol> [flags...]
# Compiles one file and prints the chosen function's instructions, with
# labels and alignment directives removed, for eyeballing against the original.
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/src/game"
REL="$1"; SYM="$2"; shift 2
OUT="$ROOT/build/pilot/_peek.s"
cd "$SRC"
"$ROOT/toolchain/cc.sh" "$REL" "$OUT" -DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG \
    -I"$SRC/game" -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers "$@" 2>/dev/null
sed -n "/^$SYM:/,/^LFE/p" "$OUT" | grep -v -E '^L[A-Za-z]*[0-9]*:$|^\s*\.align' | sed 1d
