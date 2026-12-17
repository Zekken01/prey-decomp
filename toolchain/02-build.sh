#!/bin/bash
# Usage (as root in the `prey-decomp` WSL distro): 02-build.sh <apple-build-number>
# Builds Apple GCC 4.0.1 compiler proper (cc1, cc1plus, cc1obj, cc1objplus) as a
# 32-bit Linux-hosted cross compiler targeting i686-apple-darwin8.
# A 32-bit host is used on purpose: it keeps HOST_WIDE_INT the same width as on
# the original i386 Mac host, which avoids host-dependent code generation.
set -euo pipefail
VER="${1:?apple build number, e.g. 5367}"
SRC=/opt/src/gcc-$VER
BLD=/opt/build/gcc-$VER
HERE="$(cd "$(dirname "$0")" && pwd)"

if [ ! -d "$SRC" ]; then
    git -C /opt/src/gcc worktree add --detach "$SRC" "gcc-$VER"
    if [ -d "$HERE/patches" ]; then
        for p in "$HERE"/patches/*.patch; do
            [ -e "$p" ] && (cd "$SRC" && patch -p1 < "$p")
        done
    fi
fi

# Bison 3 no longer defines YYLEX, which c-parse.in uses; define it as bison 2.x did.
# Parser behaviour is unchanged. Needed for cc1 and cc1obj.
# (GCC 4.2 has a hand-written C parser and no c-parse.in.)
if [ -f "$SRC/gcc/c-parse.in" ]; then
    grep -q '^#define YYLEX yylex ()' "$SRC/gcc/c-parse.in" || \
        sed -i 's/^static int  yylex (void);$/&\n#define YYLEX yylex ()/' "$SRC/gcc/c-parse.in"
fi

mkdir -p "$BLD"
cd "$BLD"
# _FILE_OFFSET_BITS=64: without it a 32-bit binary cannot stat files on the
# Windows drive mounts (64-bit inode numbers; "Value too large for defined data type").
export CC="gcc-4.8 -m32 -D_FILE_OFFSET_BITS=64" CXX="g++-4.8 -m32 -D_FILE_OFFSET_BITS=64"
export CFLAGS="-O2 -g0 -fgnu89-inline" MAKEINFO=missing
if [ ! -f Makefile ]; then
    "$SRC/configure" \
        --build=i686-pc-linux-gnu --host=i686-pc-linux-gnu \
        --target=i686-apple-darwin8 \
        --enable-languages=c,c++,objc,obj-c++ \
        --disable-nls --disable-werror --disable-multilib \
        --prefix=/opt/applegcc/$VER
fi
make -j"$(nproc)" all-build-libiberty all-libiberty all-libcpp all-intl
# GCC 4.2 also needs libdecnumber
[ -d "$SRC/libdecnumber" ] && make -j"$(nproc)" all-libdecnumber
make configure-gcc
# The generated-source rules race under -j; a serial second pass finishes the job.
make -C gcc -j"$(nproc)" cc1plus || make -C gcc cc1plus
# C and Objective-C use the bison grammar c-parse.y (YYLEX fix above).
# None of these may block cc1plus.
for t in cc1objplus cc1 cc1obj; do
    make -C gcc "$t" || echo "WARNING: $t failed to build"
done
ls -l gcc/cc1plus

# The compiler's own headers (stdarg.h, stddef.h, float.h, SSE intrinsics).
# Assembled by hand: the Makefile's stmp-int-hdrs target also runs fixincludes,
# which is not wanted for a cross build against an unpacked SDK.
INC="$BLD/gcc/include"
mkdir -p "$INC"
cp "$SRC"/gcc/ginclude/*.h "$INC/"
for h in mmintrin.h xmmintrin.h emmintrin.h pmmintrin.h; do
    cp "$SRC/gcc/config/i386/$h" "$INC/"
done
# Apple uses its own mm_malloc.h (malloc is already 16-byte aligned on Darwin).
if [ -f "$SRC/gcc/config/i386/pmm_malloc.h" ]; then
    cp "$SRC/gcc/config/i386/pmm_malloc.h" "$INC/mm_malloc.h"
fi
grep -n 'mm_malloc' "$SRC/gcc/config.gcc" "$SRC/gcc/config/i386/t-darwin" 2>/dev/null | head -5 || true
ls "$INC"
