#!/bin/bash
# Compile one source file, assemble it and diff symbols against the original.
# Usage (Git Bash): tools/one.sh engine|game <path under src/game> [symbol...]
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mod="$1"; rel="$2"; shift 2
if [ "$mod" = game ]; then
    defs="-DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG"; flags="$ROOT/tools/flags.txt"; orig="$ROOT/orig/game_i386.so"
else
    defs="-DMACOS_X -D__DOOM_DLL__ -DID_ENABLE_CURL=1 -DHUMANHEAD -DNDEBUG"; flags="$ROOT/tools/flags_engine.txt"; orig="$ROOT/orig/PREY_i386"
fi
cfgd=PREY; [ "$mod" = game ] && cfgd=game
if [ -f "$ROOT/config/$cfgd/flags_dirs.txt" ]; then
    while read -r pre ff; do
        case "$pre" in "#"*|"") continue ;; esac
        case "$rel" in "$pre"*) flags="$ROOT/$ff" ;; esac
    done < <(tr -d '\r' < "$ROOT/config/$cfgd/flags_dirs.txt")
fi
# game.so's idLib was built without GAME_DLL: its static inits hold only sound.h constants
case "$rel" in idLib/*) defs="${defs//-DGAME_DLL/}" ;; esac
defs="${DEFS_OVERRIDE:-$defs}"
out="$ROOT/build/$mod/${rel%.*}"
mkdir -p "$(dirname "$out")"
WSLENV="DEFS" DEFS="$defs" wsl -d prey-decomp -u root -- bash -c \
  "cd '/mnt/f/fuck around/prey-decomp/src/game' && /mnt/f/fuck\ around/prey-decomp/toolchain/cc.sh -b \${CCBUILD:-5363} '$rel' '/mnt/f/fuck around/prey-decomp/build/$mod/${rel%.*}.s' \$DEFS -I'/mnt/f/fuck around/prey-decomp/src/game/game' -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers $(cat "$flags") ${FLAGS_EXTRA:-}" 2> "$out.err"
if grep -q "error:" "$out.err"; then grep -m5 "error:" "$out.err"; exit 1; fi
${PYTHON:-python} "$ROOT/tools/asfix.py" "$out.s" "$out.fixed.s" && clang --target=i386-apple-darwin8 -c "$out.fixed.s" -o "$out.o" 2>/dev/null || { echo "assemble failed"; exit 1; }
for s in "$@"; do
    echo "== $s"
    ${PYTHON:-python} "$ROOT/tools/fdiff.py" "$out.o" "$orig" "$s" | grep -E "^[-+]" | head -20
done
