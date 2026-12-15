#!/bin/bash
bash "$(dirname "$0")/09-cctools-ld.sh" > /tmp/ldbuild.log 2>&1
tail -1 /tmp/ldbuild.log
for f in /opt/build/cctools-ld/obj/*.err; do [ -s $f ] && grep -m1 -E "error" $f; done | sed 's/^[^ ]*: //' | sort | uniq -c | sort -rn | head -${1:-25}
grep -A40 "LINK FAILED" /tmp/ldbuild.log | head -45
