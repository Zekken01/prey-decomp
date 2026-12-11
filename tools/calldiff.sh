#!/bin/bash
# Diff the direct-call sequence of one game.so/PREY function: original vs our .s output.
# Usage: tools/calldiff.sh game|engine <rel .s path under build/<m>/> <mangled symbol>
set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
m="$1"; s="$ROOT/build/$m/$2"; sym="$3"
bin="$ROOT/orig/game_i386.so"; [ "$m" = engine ] && bin="$ROOT/orig/PREY_i386"
python -I "$ROOT/tools/picdis.py" "$bin" "$sym" | grep -oE "call[l]?\s+(0x[0-9a-f]+ )?<[^>]+>" | grep -oE "<[^>]+>" | tr -d '<>' \
    | grep -v "get_pc_thunk" | llvm-cxxfilt | sed 's/(.*//' > "$ROOT/build/_cd_o.txt"
n=$(grep -n "^$sym:" "$s" | head -1 | cut -d: -f1)
sed -n "$n,\$p" "$s" | awk 'NR>1 && /^_[^ ]*:$/ {exit} {print}' | grep -oE "call\s+[^*]\S*" | awk '{print $2}' \
    | sed 's/\$stub$//;s/^L//' | grep -v "get_pc_thunk" | llvm-cxxfilt | sed 's/(.*//' > "$ROOT/build/_cd_u.txt"
diff "$ROOT/build/_cd_o.txt" "$ROOT/build/_cd_u.txt"
