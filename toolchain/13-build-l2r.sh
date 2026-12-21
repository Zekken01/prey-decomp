#!/bin/bash
# Build cc1plus from the same source with clang, which evaluates function
# arguments left to right.  GCC's own source creates temporaries, SSA names and
# registers inside argument lists, so their numbers depend on the order the host
# compiler evaluates them in: right to left when cc1plus was built for an i386
# host by GCC, left to right when it was built for a PowerPC host.
# Usage (as root in the prey-decomp distro): 13-build-l2r.sh [apple build number]
# Result: /opt/build/gcc-<n>-l2r/gcc/cc1plus, used with CCBUILD=<n>-l2r.
set -euo pipefail
VER="${1:-5363}"
SRC=/opt/src/gcc-$VER
BLD=/opt/build/gcc-$VER-l2r
mkdir -p "$BLD"; cd "$BLD"
# the gcc directory drops CFLAGS, so the dialect goes into CC: under C99 inline
# rules the extern inline functions in toplev.h and cp/cfns.h do not link
F="-m32 -D_FILE_OFFSET_BITS=64 -O1 -w -fno-strict-aliasing"
export CC="clang $F -std=gnu89 -fgnu89-inline" CXX="clang++ $F" CFLAGS="-O1 -g0" MAKEINFO=missing
if [ ! -f Makefile ]; then
    "$SRC/configure" \
        --build=i686-pc-linux-gnu --host=i686-pc-linux-gnu \
        --target=i686-apple-darwin8 \
        --enable-languages=c,c++ \
        --disable-nls --disable-werror --disable-multilib \
        --prefix=/opt/applegcc/$VER-l2r
fi
make -j"$(nproc)" all-build-libiberty all-libiberty all-libcpp all-intl
make configure-gcc
make -C gcc -j"$(nproc)" cc1plus || make -C gcc cc1plus
mkdir -p gcc/include
cp -n /opt/build/gcc-$VER/gcc/include/*.h gcc/include/ || true
ls -l gcc/cc1plus
