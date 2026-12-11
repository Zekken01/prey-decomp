#!/bin/bash
# Compile one engine/game file with the tracing cc1plus (toolchain/06-trace-build.sh)
# and write the peephole2 scratch picks to build/<mod>/<file>.peep2.
# Usage (Git Bash): tools/trace.sh engine|game <path under src/game> [force]
# force: PEEP2_FORCE value, "mangled=ofs,..." (mangled name without the
# leading underscore). The object is written to build/<mod>/<file>.trace<tag>.o.
# tag: optional suffix so several traces of one file can run at once.
set -uo pipefail
command -v wsl >/dev/null 2>&1 || export PATH="$PATH:/c/Windows/System32"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mod="$1"; rel="$2"; force="${3:-}"; tag="${4:-}"
if [ "$mod" = game ]; then
    defs="-DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG"; flags="$ROOT/tools/flags.txt"
else
    defs="-DMACOS_X -D__DOOM_DLL__ -DID_ENABLE_CURL=1 -DHUMANHEAD -DNDEBUG"; flags="$ROOT/tools/flags_engine.txt"
fi
if [ "$mod" = engine ] && [ -f "$ROOT/config/PREY/flags_dirs.txt" ]; then
    while read -r pre ff; do
        case "$pre" in "#"*|"") continue ;; esac
        case "$rel" in "$pre"*) flags="$ROOT/$ff" ;; esac
    done < <(tr -d '\r' < "$ROOT/config/PREY/flags_dirs.txt")
fi
out="$ROOT/build/$mod/${rel%.*}"
mkdir -p "$(dirname "$out")"
WSLENV="DEFS:PEEP2_FORCE" PEEP2_FORCE="$force" DEFS="$defs" wsl -d prey-decomp -u root -- bash -c \
  "cd '/mnt/f/fuck around/prey-decomp/src/game' && PEEP2_TRACE=1 /mnt/f/fuck\ around/prey-decomp/toolchain/cc.sh -b 5363t '$rel' '/mnt/f/fuck around/prey-decomp/build/$mod/${rel%.*}.trace$tag.s' \$DEFS -I'/mnt/f/fuck around/prey-decomp/src/game/game' -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers $(tr -d '\r\n' < "$flags")" 2>&1 | grep '^PEEP2' > "$out$tag.peep2"
python "$ROOT/tools/asfix.py" "$out.trace$tag.s" "$out.trace$tag.fixed.s" && clang --target=i386-apple-darwin8 -c "$out.trace$tag.fixed.s" -o "$out.trace$tag.o" 2>/dev/null || echo "assemble failed"
wc -l < "$out$tag.peep2"
