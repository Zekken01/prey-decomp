#!/bin/bash
# Usage (inside the WSL distro): compile_all.sh <dir under src/game | list.txt> [flags...]
# A .txt argument is a file of source paths (relative to src/game), one per line.
# Compiles every .cpp under the directory with Apple GCC and prints a
# per-file error count. Output goes to build/pilot/<dir>/<file>.s and .err.
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/src/game"
DIR="$1"; shift
OUT="${OUTDIR:-$ROOT/build/pilot}"
mkdir -p "$OUT"
export ROOT SRC OUT
export FLAGS="$*"
# Optional per-directory flag files (see config/PREY/flags_dirs.txt).
export FLAGDIRS="${FLAGDIRS:-}"
cd "$SRC"
one() {
    rel="$1"
    o="$OUT/${rel%.*}"
    mkdir -p "$(dirname "$o")"
    # shellcheck disable=SC2086
    f="$FLAGS"
    if [ -n "${FLAGDIRS:-}" ] && [ -f "$FLAGDIRS" ]; then
        while read -r pre ff; do
            case "$pre" in "#"*|"") continue ;; esac
            case "$rel" in "$pre"*) f="$(cat "$ROOT/$ff")" ;; esac
        done < <(tr -d '\r' < "$FLAGDIRS")
    fi
    d="${DEFS:--DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG}"
    # game.so's idLib was built without GAME_DLL: its static inits hold only sound.h constants
    case "$rel" in idLib/*) d="${d//-DGAME_DLL/}" ;; esac
    # per-file __DATE__/__TIME__ (config/<module>/file_dates.txt, next to FLAGDIRS)
    inc=""
    fd="$(dirname "${FLAGDIRS:-/nonexistent}")/file_dates.txt"
    if [ -f "$fd" ]; then
        line=$(tr -d '\r' < "$fd" | awk -F'\t' -v r="$rel" '$1==r {print; exit}')
        if [ -n "$line" ]; then
            h="/tmp/pdd/$(echo "$rel" | tr '/.' '__').h"; mkdir -p /tmp/pdd
            echo "$line" | awk -F'\t' '{printf "#undef __DATE__\n#define __DATE__ \"%s\"\n#undef __TIME__\n#define __TIME__ \"%s\"\n", $2, $3}' > "$h"
            inc="-include $h"
        fi
    fi
    "$ROOT/toolchain/cc.sh" -b "${CCBUILD:-5363}" "$rel" "$o.s" $d $inc \
        -I"$SRC/game" -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers \
        $f 2> "$o.err"
    rc=$?
    echo "$rc $(grep -c 'error' "$o.err") $rel"
}
export -f one
if [ -f "$DIR" ]; then LIST=$(cat "$DIR"); elif [ -f "$ROOT/$DIR" ]; then LIST=$(cat "$ROOT/$DIR"); else LIST=$(find "$DIR" -name '*.cpp' | sort); fi
echo "$LIST" | tr -d '\r' | grep . | xargs -P "$(nproc)" -I{} bash -c 'one "{}"' > "$OUT/_summary.txt"
sort -k3 "$OUT/_summary.txt" -o "$OUT/_summary.txt"
total=$(wc -l < "$OUT/_summary.txt")
ok=$(awk '$1==0' "$OUT/_summary.txt" | wc -l)
echo "compiled clean: $ok / $total"
awk '$1!=0 {print "  FAIL errors=" $2, $3}' "$OUT/_summary.txt"
