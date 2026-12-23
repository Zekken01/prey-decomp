#!/bin/bash
# Unpack the true Xcode 2.4.1 SDK and compiler package inside the distro.
# Run as root in the `prey-decomp` WSL distro after extracting the two
# Archive.pax.gz payloads from the Xcode image into sdk/xcode241/.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
command -v cpio >/dev/null || apt-get install -y -q cpio
for p in MacOSX10.4.Universal gcc4.0; do
    D=/opt/xcode241/$p
    rm -rf "$D"; mkdir -p "$D"
    (cd "$D" && gzip -dc "$HERE/xcode241/$p/Archive.pax.gz" | cpio -idm --quiet 2>&1 | tail -3 || true)
    echo "== $p: $(du -sh "$D" | cut -f1)"; find "$D" -maxdepth 3 | head -12
done
S=$(find /opt/xcode241/MacOSX10.4.Universal -maxdepth 4 -type d -name 'MacOSX10.4u.sdk' | head -1)
echo "SDK at: $S"
mkdir -p /opt/sdk && ln -sfn "$S" /opt/sdk/MacOSX10.4u.sdk
ls "$S/usr/include/c++" "$S/usr/include/c++/4.0.0" | grep -E 'apple|^[0-9]' ; ls "$S/usr/lib/gcc"/* 2>/dev/null
grep -o 'MAC_OS_X_VERSION_10_[0-9]*' "$S/usr/include/AvailabilityMacros.h" | sort -u | tr '\n' ' '; echo
echo "== shipped compiler"
find /opt/xcode241/gcc4.0 -name 'cc1plus' -o -name 'gcc-4.0' -o -name 'g++-4.0' | head
C=$(find /opt/xcode241/gcc4.0 -path '*i686-apple-darwin8*' -name cc1plus | head -1)
[ -n "$C" ] && strings -a "$C" | grep -m3 -E 'Apple Computer, Inc\. build [0-9]+'
