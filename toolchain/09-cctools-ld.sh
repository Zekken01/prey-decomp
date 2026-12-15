#!/bin/bash
# Build Apple's classic ld (cctools-622.5.1) as a 32-bit Linux program.
# Linux has no Mach, so toolchain/ldcompat supplies the few Mach headers
# and calls ld uses. Usage: 09-cctools-ld.sh [probe]
set -u
R="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$R/upstream/cctools-dl/src/cctools-cctools-622.5.1"
B=/opt/build/cctools-ld
rm -rf $B; mkdir -p $B/obj; cp -r "$SRC"/. $B/src; cp -r "$R/toolchain/ldcompat" $B/compat
COMPAT=$B/compat
# Apple's own thread-state and byte-order headers, from the 10.4u SDK (APSL).
SDKI=/opt/sdk/MacOSX10.4u.sdk/usr/include
for h in mach/machine/thread_status.h mach/machine/thread_state.h \
         mach/i386/thread_status.h mach/i386/fp_reg.h mach/i386/thread_state.h \
         mach/ppc/thread_status.h mach/ppc/thread_state.h mach/ppc/_types.h \
         i386/eflags.h architecture/byte_order.h; do
  mkdir -p $COMPAT/include/$(dirname $h)
  # glibc always defines _POSIX_C_SOURCE, which would hide the Mach names.
  sed 's/_POSIX_C_SOURCE/LDCOMPAT_POSIX_ONLY/g' $SDKI/$h > $COMPAT/include/$h; done
CF="-m32 -D_FILE_OFFSET_BITS=64 -O1 -g -w -fcommon -fno-strict-aliasing -I$COMPAT/include -I$B/src/include -I$B/src/ld -DNeXT -D__LITTLE_ENDIAN__=1 -D__DYNAMIC__ -include $COMPAT/include/ldcompat_pre.h"
fail=0
cc1() { # dir file
  X=""; [ $1 = ld ] && X="-DDEBUG"
  if ! gcc $CF $X -c -o $B/obj/$1_$(basename $2 .c).o $B/src/$1/$2 2>$B/obj/$1_$2.err; then
    fail=$((fail+1)); echo "FAIL $1/$2: $(grep -m1 -E 'error' $B/obj/$1_$2.err)"; fi; }
for f in $(sed -n '/^CFILES/,/^$/p' $B/src/libstuff/Makefile | tr -d '\\' | sed 's/CFILES =//' | tr ' ' '\n' | grep '\.c$'); do cc1 libstuff $f; done
for f in $(sed -n '/^CFILES/,/^$/p' $B/src/ld/Makefile | tr -d '\\' | sed 's/CFILES =//' | tr ' ' '\n' | grep '\.c$'); do cc1 ld $f; done
gcc $CF -c -o $B/obj/ldcompat.o $COMPAT/ldcompat.c 2>$B/obj/ldcompat.err || { fail=$((fail+1)); echo "FAIL ldcompat.c: $(grep -m1 error $B/obj/ldcompat.err)"; }
echo "compile failures: $fail"
[ $fail = 0 ] || exit 1
cd $B/obj && printf 'const char ldVersionString[] = "@(#)PROGRAM:ld  PROJECT:cctools-622.5.1  DEVELOPER:prey-decomp\\n";\nconst char apple_version[] = "cctools-622.5.1";\n' > vers.c && gcc -m32 -c vers.c
ar rcs $B/libstuff.a $B/obj/libstuff_*.o
# libstuff is an archive, as in Apple's build: ld.c overrides some of its members.
gcc -m32 -o $B/ld $(ls $B/obj/*.o | grep -v /libstuff_) $B/libstuff.a 2>$B/link.err || { echo "LINK FAILED"; grep -E "undefined reference" $B/link.err | sed 's/.*undefined reference to//' | sort | uniq -c | sort -rn | head -40; exit 1; }
cp $B/ld "$R/toolchain/bin/ld-classic" 2>/dev/null || { mkdir -p "$R/toolchain/bin"; cp $B/ld "$R/toolchain/bin/ld-classic"; }
echo "built $R/toolchain/bin/ld-classic"
