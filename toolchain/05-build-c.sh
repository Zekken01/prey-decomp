#!/bin/bash
# Build cc1 (C) and cc1obj (Objective-C) for an already configured compiler.
# Usage (as root in the prey-decomp distro): 05-build-c.sh <apple-build-number>
set -uo pipefail
VER="${1:?apple build number}"
SRC=/opt/src/gcc-$VER
BLD=/opt/build/gcc-$VER
grep -q '^#define YYLEX yylex ()' "$SRC/gcc/c-parse.in" || \
    sed -i 's/^static int  yylex (void);$/&\n#define YYLEX yylex ()/' "$SRC/gcc/c-parse.in"
cd "$BLD/gcc"
rm -f c-parse.y c-parse.c objc/objc-parse.y objc/objc-parse.c
for t in cc1 cc1obj; do
    make "$t" 2>&1 | grep -E ' error|Error ' | head -5
    ls -l "$t"
done
