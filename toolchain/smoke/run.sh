#!/bin/bash
# Smoke test for the cross compiler. Run inside the WSL distro.
set -euo pipefail
cd "$(dirname "$0")"
BUILD="${1:-5363}"
echo | /opt/build/gcc-$BUILD/gcc/cc1plus -version -quiet -o /dev/null 2>&1 | sed -n '1,2p'
../cc.sh -b "$BUILD" smoke.cpp smoke-pic.s -O2 -fPIC
../cc.sh -b "$BUILD" smoke.cpp smoke-nopic.s -O2 -mdynamic-no-pic
echo "pc thunk uses: pic=$(grep -c get_pc_thunk smoke-pic.s || true) nopic=$(grep -c get_pc_thunk smoke-nopic.s || true)"
sed -n '/^__Z5ApplyPK4Basef:/,/ret/p' smoke-nopic.s
grep -E '^\s*\.(section|subsections_via_symbols|text|const|literal4)' smoke-nopic.s | sort | uniq -c
