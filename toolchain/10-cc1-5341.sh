#!/bin/bash
# Build the C compiler (cc1) of Apple GCC build 5341 (Xcode 2.3), which
# SecuROM's bundle was compiled with. 02-build.sh only builds cc1plus for it.
# Run inside the prey-decomp WSL distro after 02-build.sh 5341.
set -euo pipefail
S=/opt/src/gcc-5341/gcc
grep -q '^#define YYLEX yylex ()' $S/c-parse.in || \
    sed -i 's/^static int  yylex (void);$/&\n#define YYLEX yylex ()/' $S/c-parse.in
cd /opt/build/gcc-5341/gcc
rm -f c-parse.y c-parse.c
make cc1
ls -la cc1
