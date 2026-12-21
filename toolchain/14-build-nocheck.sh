#!/bin/bash
# Build cc1plus with the configure options of Apple's own build_gcc:
# --disable-checking (02-build.sh leaves ENABLE_ASSERT_CHECKING on) and
# --with-arch=nocona --with-tune=generic.
# Usage (as root in the prey-decomp distro): 14-build-nocheck.sh [apple build number]
# Result: /opt/build/gcc-<n>-nochk/gcc/cc1plus, used with CCBUILD=<n>-nochk.
set -euo pipefail
VER="${1:-5363}"
SRC=/opt/src/gcc-$VER
BLD=/opt/build/gcc-$VER-nochk
mkdir -p "$BLD"; cd "$BLD"
export CC="gcc-4.8 -m32 -D_FILE_OFFSET_BITS=64" CXX="g++-4.8 -m32 -D_FILE_OFFSET_BITS=64"
export CFLAGS="-O2 -g0 -fgnu89-inline" MAKEINFO=missing
if [ ! -f Makefile ]; then
    "$SRC/configure" --disable-checking \
        --build=i686-pc-linux-gnu --host=i686-pc-linux-gnu \
        --target=i686-apple-darwin8 \
        --with-arch=nocona --with-tune=generic \
        --enable-languages=c,c++ \
        --disable-nls --disable-werror --disable-multilib \
        --prefix=/opt/applegcc/$VER-nochk
fi
make -j"$(nproc)" all-build-libiberty all-libiberty all-libcpp all-intl
make configure-gcc
make -C gcc -j"$(nproc)" cc1plus || make -C gcc cc1plus
mkdir -p gcc/include
cp -n /opt/build/gcc-$VER/gcc/include/*.h gcc/include/ || true
grep -n "ENABLE_ASSERT_CHECKING" gcc/auto-host.h
ls -l gcc/cc1plus
