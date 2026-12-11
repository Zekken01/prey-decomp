#!/bin/bash
# Compile one engine/game file with a given flag string and report how many of its
# functions match. Usage (Git Bash): tools/flagtest.sh engine|game <path under src/game> "<flags>"
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mod="$1"; rel="$2"; flags="$3"
if [ "$mod" = game ]; then defs="-DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG"; orig="$ROOT/orig/game_i386.so"
else defs="-DMACOS_X -D__DOOM_DLL__ -DID_ENABLE_CURL=1 -DHUMANHEAD -DNDEBUG"; orig="$ROOT/orig/PREY_i386"; fi
tag=$(echo "${CCBUILD:-5363}$flags" | md5sum | cut -c1-8)
out="$ROOT/build/flagtest/$tag"; rm -rf "$out"; mkdir -p "$out/$(dirname "$rel")"
WSLENV="DEFS:CCBUILD" DEFS="$defs" wsl -d prey-decomp -u root -- bash -c \
  "cd '/mnt/f/fuck around/prey-decomp/src/game' && /mnt/f/fuck\ around/prey-decomp/toolchain/cc.sh -b \${CCBUILD:-5363} '$rel' '/mnt/f/fuck around/prey-decomp/build/flagtest/$tag/${rel%.cpp}.s' \$DEFS -I'/mnt/f/fuck around/prey-decomp/src/game/game' -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers $flags" 2>/dev/null
python "$ROOT/tools/check.py" "$out" "$orig" --list 2>/dev/null | grep -E "match .* differ" | head -1 | sed "s|\$| [$flags]|"
