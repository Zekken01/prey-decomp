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
# config/oink/fileflags.txt: extra flags, and the directory the file was
# built in (its stabs record it); that path is made a link to our copy.
ff="$(grep -v '^#' "$ROOT/config/oink/fileflags.txt" 2>/dev/null | awk -v r="$rel" '$1==r{$1="";print}')"
if [ -n "$ff" ]; then
  set -- $ff; bdir="$1"; shift; flags="$flags $*"
  # assembly is preprocessed by its full path (its stabs name it)
  case "$rel" in *.s) srcarg="$bdir/$(basename "$rel")"; flags="$*";; *) srcarg="$(basename "$rel")";; esac
  wsl -d prey-decomp -u root -- bash -c \
    "mkdir -p '$(dirname "$bdir")' && ln -sfn '$WR/src/oink/$(dirname "$rel")' '$bdir' && cd '$bdir' && '$WR/toolchain/cc.sh' -b ${CCBUILD:-5341} '$srcarg' '$WR/build/oink/obj/${rel%.*}.s' -I'$WR/src/oink' $flags" 2> "$out.err" </dev/null
else
wsl -d prey-decomp -u root -- bash -c \
  "cd '$WR/src/oink' && '$WR/toolchain/cc.sh' -b ${CCBUILD:-5341} '$rel' '$WR/build/oink/obj/${rel%.*}.s' -I'$WR/src/oink' $flags" 2> "$out.err" </dev/null
fi
if grep -q "error:" "$out.err"; then grep -m5 "error:" "$out.err"; exit 1; fi
[ -s "$out.s" ] || { echo "compile failed"; head -5 "$out.err"; exit 1; }
# Assemble with Apple's own assembler (toolchain/11-cctools-as.sh), which
# keeps .stabs debug entries and writes the old object layout; OINK_AS=llvm
# uses clang's assembler instead.
if [ "${OINK_AS:-classic}" = classic ]; then
  # The Xcode 2.3 assembler encoded a register-register xchg with its
  # operands the other way round from cctools-622's: swap them in the text.
  # assembly built with -g was fed to "as -g" through a pipe ({standard input})
  b0="$(basename "${rel%.*}")"
  case "$rel $flags" in *.s*" -g"*) asg="/tmp/as-classic -g -o '$b0.o' < '$b0.cls.s'";; *) asg="/tmp/as-classic '$b0.cls.s' -o '$b0.o'";; esac
  sed -E 's/^([[:space:]]*xchg[bwl]?[[:space:]]+)(%[a-z]+),[[:space:]]*(%[a-z]+)[[:space:]]*$/\1\3, \2/' "$out.s" |
    # a label holding bytes no identifier can (a name the original's symbol
    # table has damaged) is written quoted, which Apple's as accepts
    LC_ALL=C sed -E 's/^(_[^[:space:]:"]*[^[:print:]][^[:space:]:"]*):$/"\1":/' > "$out.cls.s"
  wsl -d prey-decomp -u root -- bash -c \
    "cp '$WR/toolchain/bin/as-classic' /tmp/as-classic 2>/dev/null; chmod +x /tmp/as-classic; cd '$WR/build/oink/obj/$(dirname "$rel")' && $asg" </dev/null 2>"$out.as.err" || { echo "assemble failed"; head -3 "$out.as.err"; exit 1; }
else
  ${PYTHON:-python} "$ROOT/tools/asfix.py" "$out.s" "$out.fixed.s" && clang --target=i386-apple-darwin8 -c "$out.fixed.s" -o "$out.o" 2>/dev/null || { echo "assemble failed"; exit 1; }
fi
${PYTHON:-python} "$ROOT/tools/compare.py" "$out.o" "${OINK_TARGET:-$ROOT/build/oink/payload.bundle}"
