#!/bin/bash
# Add call-graph tracing to the tracing cc1plus at /opt/build/gcc-5363t
# (build it first with 06-trace-build.sh).
# With CG_TRACE set, the compiler prints to stderr:
#   CGA <function>               the call graph analyses a function body
# A callee's caller list is built newest first, so this order decides the
# order in which one inlining step copies a callee into its callers, and
# with it the order functions are emitted in.
# The source tree and the normal build are not changed.
# Runs inside the prey-decomp distro.
set -euo pipefail
SRC=/opt/src/gcc-5363/gcc
T=/opt/build/gcc-5363t
[ -d "$T" ] || { echo "run 06-trace-build.sh first"; exit 1; }
cd "$T/gcc"
mkdir -p trace
python3 - "$SRC/cgraphunit.c" trace/cgraphunit.c <<'EOF'
import sys
s = open(sys.argv[1]).read()
a = '''  current_function_decl = decl;

  /* First kill forward declaration so reverse inlining works properly.  */
  cgraph_create_edges (node, DECL_SAVED_TREE (decl));'''
b = '''  current_function_decl = decl;
  if (getenv ("CG_TRACE"))
    fprintf (stderr, "CGA %s\\n", IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (decl)));

  /* First kill forward declaration so reverse inlining works properly.  */
  cgraph_create_edges (node, DECL_SAVED_TREE (decl));'''
assert s.count(a) == 1
s = s.replace(a, b)
open(sys.argv[2], "w").write(s)
EOF
CMD=$( (make -n -W "$SRC/cgraphunit.c" cgraphunit.o 2>/dev/null || true) | grep -F "$SRC/cgraphunit.c -o cgraphunit.o" | head -1 || true)
[ -n "$CMD" ] || { echo "no compile command"; exit 1; }
CMD=${CMD//"$SRC/cgraphunit.c"/trace/cgraphunit.c}
echo "$CMD"
rm -f cgraphunit.o
eval "$CMD"
make cc1plus
ls -la cc1plus
