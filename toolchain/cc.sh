#!/bin/bash
# Compile one C, C++, Objective-C or Objective-C++ file to Darwin i386 assembly
# with Apple GCC 4.0.1. The compiler proper is picked from the file extension.
# Runs inside the `prey-decomp` WSL distro. From Windows:
#   wsl -d prey-decomp -u root -- bash "/mnt/f/fuck around/prey-decomp/toolchain/cc.sh" [-b 5367] in.cpp out.s [flags...]
#
# Header search order mirrors the real Apple driver:
#   libstdc++ (SDK), libstdc++ target dir, the compiler's own headers
#   (stdarg.h, xmmintrin.h; from this build, not the SDK), then SDK usr/include.
# The libstdc++ dirs use -I, not -isystem: this cross build wraps -isystem
# headers in an implicit extern "C", which breaks templates.
# The SDK is the one from Xcode 2.4.1, unpacked by sdk/unpack-xcode241.sh;
# /opt/sdk/MacOSX10.4u.sdk is a link to it.
set -euo pipefail
BUILD=5363
if [ "${1:-}" = "-b" ]; then BUILD="$2"; shift 2; fi
IN="$1"; OUT="$2"; shift 2
# Files the original compiled through another path (config/srcpaths.txt:
# path under src/game, TAB, the original's path). GCC names a file's static
# initialiser after the input path when the file exports nothing, so the
# path has to be the same. The original tree is rebuilt under /Volumes in
# the distro, with links back into src/game.
SRCMAP="$(cd "$(dirname "$0")/.." && pwd)/config/srcpaths.txt"
if [ -f "$SRCMAP" ]; then
    MAPPED=$(tr -d '\r' < "$SRCMAP" | awk -F'\t' -v r="$IN" '$1==r {print $2; exit}')
    SEED=$(tr -d '\r' < "$SRCMAP" | awk -F'\t' -v r="$IN" '$1==r {print $3; exit}')
    if [ -n "$MAPPED" ]; then
        TOP="${IN%%/*}"
        BASE="${MAPPED%%/sys/osx/SubProjects/*}"
        mkdir -p "$BASE/sys/osx/SubProjects"
        [ -e "$BASE/$TOP" ] || ln -s "$PWD/$TOP" "$BASE/$TOP" 2>/dev/null || true
        IN="$MAPPED"
        [ -n "$SEED" ] && set -- "$@" "-frandom-seed=$SEED"
    fi
fi
GCC=/opt/build/gcc-$BUILD/gcc
SDK=/opt/sdk/MacOSX10.4u.sdk
ASM=""
case "$IN" in
    *.s) CC1=cc1; ASM=1 ;;	# assembler source: preprocess only
    *.c) CC1=cc1 ;;
    *.m) CC1=cc1obj ;;
    *.mm) CC1=cc1objplus ;;
    *) CC1=cc1plus ;;
esac
ARGS=(-nostdinc)
if [ -d "$SDK" ] && [ "$CC1" != cc1 ] && [ "$CC1" != cc1obj ]; then
    CXX="$SDK/usr/include/c++/4.0.0"
    ARGS+=(-I"$CXX")
    for t in i686-apple-darwin8 i686-apple-darwin9 i686-apple-darwin10; do
        if [ -d "$CXX/$t" ]; then ARGS+=(-I"$CXX/$t"); break; fi
    done
    ARGS+=(-I"$CXX/backward")
fi
# Compiler's own headers: the ones Xcode shipped inside the SDK when present,
# otherwise the set assembled from the GCC source by 02-build.sh.
GCCINC="$SDK/usr/lib/gcc/i686-apple-darwin8/4.0.1/include"
[ -d "$GCCINC" ] || GCCINC="$GCC/include"
ARGS+=(-isystem "$GCCINC")
if [ -d "$SDK" ]; then
    ARGS+=(-isystem "$SDK/usr/include" -F"$SDK/System/Library/Frameworks")
fi
# Mac OS X libc qsort (BSD), not glibc's: GCC 4.0 sorts stack slots with
# qsort and no tie-break, so the host qsort decides equal-size slot order.
QS=/opt/bsdqsort.so
if [ -f "$QS" ] && [ -z "${NO_BSDQSORT:-}" ]; then export LD_PRELOAD="$QS"; fi
if [ -n "$ASM" ]; then exec "$GCC/$CC1" -E -lang-asm -quiet "${ARGS[@]}" "$@" "$IN" -o "$OUT"; fi
exec "$GCC/$CC1" -quiet "${ARGS[@]}" "$@" "$IN" -o "$OUT"
