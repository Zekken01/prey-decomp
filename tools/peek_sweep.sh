#!/bin/bash
# Usage (inside the WSL distro): peek_sweep.sh <file> <mangled symbol> <reference.txt>
# Tries a few tuning flag sets and reports how many instruction lines differ
# from a reference listing (one instruction per line, AT&T syntax, hex or
# decimal immediates, branch targets ignored).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REL="$1"; SYM="$2"; REF="$3"
norm() {
    # mnemonic + operands; drop branch targets; hex immediates/offsets -> decimal
    sed -E 's/^\s+//; s/\s+/ /g; s/, /,/g; s/^(j[a-z]+|call|jmp) .*/\1 TARGET/; s/^retl$/ret/' |
    perl -pe 's/(-?)0x([0-9a-f]+)/$1.hex($2)/ge'
}
grep -n 'mtune\|march' /opt/src/gcc-5367/gcc/config/i386/darwin.h | head -8
norm < "$REF" > /tmp/ref.norm
for flags in "" "-mtune=prescott" "-march=pentium-m -mtune=prescott" "-march=prescott" "-mtune=pentium-m" "-march=pentium-m" "-mtune=pentium4" "-march=i686" "-msse2 -mtune=prescott" "-march=nocona -mtune=nocona" "-mtune=nocona"; do
    # shellcheck disable=SC2086
    bash "$HERE/peek.sh" "$REL" "$SYM" -O3 -fPIC -fomit-frame-pointer $flags | norm > /tmp/ours.norm
    d=$(diff /tmp/ref.norm /tmp/ours.norm | grep -c '^[<>]')
    echo "diff_lines=$d ref=$(wc -l < /tmp/ref.norm) ours=$(wc -l < /tmp/ours.norm)  flags: -O3 -fPIC -fomit-frame-pointer $flags"
done
