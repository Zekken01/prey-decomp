#!/bin/bash
# Build several Apple GCC versions: 04-build-versions.sh 5363 5341 ...
HERE="$(cd "$(dirname "$0")" && pwd)"
for v in "$@"; do
    echo "=== $v"
    bash "$HERE/03-rebuild-and-test.sh" "$v" clean 2>&1 | grep -E 'build exit|cc1plus|GNU C'
done
