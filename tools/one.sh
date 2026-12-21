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
# per-file __DATE__/__TIME__ of the original build
if [ -f "$ROOT/config/$cfgd/file_dates.txt" ]; then
    line=$(tr -d '\r' < "$ROOT/config/$cfgd/file_dates.txt" | awk -F'\t' -v r="$rel" '$1==r {print; exit}')
    if [ -n "$line" ]; then
        h="/tmp/pdd/$(echo "$rel" | tr '/.' '__').h"
        hdr=$(echo "$line" | awk -F'\t' '{printf "#undef __DATE__\\n#define __DATE__ \\\"%s\\\"\\n#undef __TIME__\\n#define __TIME__ \\\"%s\\\"\\n", $2, $3}')
        wsl -d prey-decomp -u root -- bash -c "mkdir -p /tmp/pdd && printf '$hdr' > '$h'"
        defs="$defs -include $h"
    fi
fi
out="$ROOT/build/$mod/${rel%.*}"
# WSL view of the repository root (Git Bash gives /f/..., WSL wants /mnt/f/...)
WR="/mnt/$(echo "$ROOT" | sed -E 's#^/?([a-zA-Z]):?/#\L\1/#')"
# a failed compile must not leave the previous output to be reassembled
rm -f "$out.s"
mkdir -p "$(dirname "$out")"
WSLENV="DEFS:CCBUILD:PEEP2_TRACE:PEEP2_FORCE:CG_TRACE:CG_ORDER:SV_TRACE" DEFS="$defs" wsl -d prey-decomp -u root -- bash -c \
  "cd '$WR/src/game' && '$WR/toolchain/cc.sh' -b \${CCBUILD:-5363} '$rel' '$WR/build/$mod/${rel%.*}.s' \$DEFS -I'$WR/src/game/game' -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers $(cat "$flags") ${FLAGS_EXTRA:-}" 2> "$out.err"
if grep -q "error:" "$out.err"; then grep -m5 "error:" "$out.err"; exit 1; fi
[ -s "$out.s" ] || { echo "compile failed: no output"; head -5 "$out.err"; exit 1; }
${PYTHON:-python} "$ROOT/tools/asfix.py" "$out.s" "$out.fixed.s" && clang --target=i386-apple-darwin8 -c "$out.fixed.s" -o "$out.o" 2>/dev/null || { echo "assemble failed"; exit 1; }
for s in "$@"; do
    echo "== $s"
    ${PYTHON:-python} "$ROOT/tools/fdiff.py" "$out.o" "$orig" "$s" | grep -E "^[-+]" | head -20
done
