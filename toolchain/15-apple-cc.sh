#!/bin/bash
# Set up Apple's own cc1 and cc1plus (GCC 4.0.1 build 5367, Intel slice of the
# binaries in Xcode 2.4.1, unpacked to /opt/xcode241 by sdk/unpack-xcode241.sh)
# to run on Linux through applecc/machorun.c. Use with CCBUILD=apple.
# Usage (as root in the prey-decomp distro): 15-apple-cc.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC=/opt/xcode241/gcc4.0/usr/libexec/gcc/i686-apple-darwin8/4.0.1
OUT=/opt/build/gcc-apple/gcc
mkdir -p "$OUT"
# linked high so the image's own range (0x1000 to 0x40579000) is free
gcc -m32 -O1 -g -no-pie -fno-pie -w -Wl,-Ttext-segment=0x60000000 "$HERE/applecc/machorun.c" -o "$OUT/machorun"
for c in cc1 cc1plus; do
    cp "$OUT/machorun" "$OUT/$c"
    python3 - "$SRC/$c" "$OUT/$c.macho" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
n = struct.unpack(">I", d[4:8])[0]
for i in range(n):
    cpu, sub, off, size, al = struct.unpack(">5I", d[8 + 20 * i:28 + 20 * i])
    if cpu == 7: open(sys.argv[2], "wb").write(d[off:off + size])
PY
done
echo 'int f(int a){return a*3;}' > /tmp/t.cpp
"$OUT/cc1plus" -quiet -version -O2 /tmp/t.cpp -o - 2>&1 | head -30
