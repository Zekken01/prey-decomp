#!/bin/bash
# Compile one SecuROM source file (src/oink/...) and compare it with the
# decrypted bundle from tools/oinkextract.py.
# Usage (Git Bash): tools/oinkcc.sh <path under src/oink> [extra flags]
set -uo pipefail
command -v wsl >/dev/null 2>&1 || export PATH="$PATH:/c/Windows/System32"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
rel="$1"; shift
flags="$(tr -d '\r\n' < "$ROOT/tools/flags_oink.txt") $*"
WR="/mnt/$(echo "$ROOT" | sed -E 's#^/?([a-zA-Z]):?/#\L\1/#')"
out="$ROOT/build/oink/obj/${rel%.*}"
mkdir -p "$(dirname "$out")"
rm -f "$out.s"
wsl -d prey-decomp -u root -- bash -c \
  "cd '$WR/src/oink' && '$WR/toolchain/cc.sh' -b \${CCBUILD:-5363} '$rel' '$WR/build/oink/obj/${rel%.*}.s' -I'$WR/src/oink' $flags" 2> "$out.err" </dev/null
if grep -q "error:" "$out.err"; then grep -m5 "error:" "$out.err"; exit 1; fi
[ -s "$out.s" ] || { echo "compile failed"; head -5 "$out.err"; exit 1; }
${PYTHON:-python} "$ROOT/tools/asfix.py" "$out.s" "$out.fixed.s" && clang --target=i386-apple-darwin8 -c "$out.fixed.s" -o "$out.o" 2>/dev/null || { echo "assemble failed"; exit 1; }
${PYTHON:-python} "$ROOT/tools/compare.py" "$out.o" "${OINK_TARGET:-$ROOT/build/oink/payload.bundle}"
