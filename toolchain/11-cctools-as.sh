#!/bin/bash
# Build Apple's old i386 assembler (cctools-622.5.1 as, GNU as 1.38 based)
# for Linux. Unlike LLVM's assembler it reads .stabs debug directives, which
# the SecuROM bundle's -g objects need. Uses the shims and libstuff from
# 09-cctools-ld.sh (run that first). Output: toolchain/bin/as-classic.
set -u
R="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$R/upstream/cctools-dl/src/cctools-cctools-622.5.1"
[ -d "$SRC" ] || SRC="$R/../prey-decomp/upstream/cctools-dl/src/cctools-cctools-622.5.1"
L=/opt/build/cctools-ld
B=/opt/build/cctools-as
rm -rf $B; mkdir -p $B/obj; cp -r "$SRC"/. $B/src
COMPAT=$L/compat
CF="-m32 -D_FILE_OFFSET_BITS=64 -O1 -g -w -fcommon -fno-strict-aliasing -I$COMPAT/include -I$B/src/include -I$B/src/as -DNeXT -DNeXT_MOD -DI386 -Di486 -Di586 -Di686 -D__LITTLE_ENDIAN__=1 -include $COMPAT/include/ldcompat_pre.h"
fail=0
for f in app.c as.c atof-generic.c atof-ieee.c expr.c fixes.c flonum-const.c \
	 flonum-copy.c flonum-mult.c frags.c hash.c hex-value.c input-file.c \
	 input-scrub.c layout.c messages.c obstack.c read.c sections.c \
	 symbols.c write_object.c xmalloc.c i386.c; do
  if ! gcc $CF -c -o $B/obj/${f%.c}.o $B/src/as/$f 2>$B/obj/$f.err; then
    fail=$((fail+1)); echo "FAIL $f: $(grep -m1 -E 'error' $B/obj/$f.err)"; fi
done
echo "compile failures: $fail"
[ $fail = 0 ] || exit 1
cd $B/obj && printf 'const char apple_version[] = "cctools-622.5.1";\n' > vers.c && gcc -m32 -c vers.c
gcc -m32 -o $B/as $B/obj/*.o $L/obj/ldcompat.o $L/libstuff.a 2>$B/link.err || { echo "LINK FAILED"; grep -E "undefined reference" $B/link.err | sed 's/.*undefined reference to//' | sort | uniq -c | sort -rn | head -40; exit 1; }
mkdir -p "$R/toolchain/bin"; cp $B/as "$R/toolchain/bin/as-classic"
echo "built $R/toolchain/bin/as-classic"
