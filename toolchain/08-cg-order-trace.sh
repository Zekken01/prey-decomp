#!/bin/bash
# Add emission-order tracing to the tracing cc1plus at /opt/build/gcc-5363t
# (after 06-trace-build.sh and 07-cg-trace-build.sh).
# With CG_ORDER set, cgraph_expand_all_functions prints to stderr, before
# expanding anything:
#   CGN <uid> <out> <name> <- <caller uid> ...   every node, cgraph_nodes order,
#                                                with its callers, newest first
#   CGE <uid> <name>                              each function, in emission order
# The source tree and the normal build are not changed.
set -euo pipefail
SRC=/opt/src/gcc-5363/gcc
T=/opt/build/gcc-5363t
[ -f "$T/gcc/trace/cgraphunit.c" ] || { echo "run 07-cg-trace-build.sh first"; exit 1; }
cd "$T/gcc"
python3 - trace/cgraphunit.c <<'PY'
import sys
p = sys.argv[1]; s = open(p).read()
if "CG_ORDER" in s:
    sys.exit(0)
a = '''  order_pos = cgraph_postorder (order);
  gcc_assert (order_pos == cgraph_n_nodes);
'''
b = a + '''  if (getenv ("CG_ORDER"))
    {
      struct cgraph_node *n;
      struct cgraph_edge *e;
      for (n = cgraph_nodes; n; n = n->next)
        {
          fprintf (stderr, "CGN %d %d %s <-", n->uid, n->output,
                   IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (n->decl)));
          for (e = n->callers; e; e = e->next_caller)
            fprintf (stderr, " %d", e->caller->uid);
          fprintf (stderr, "\\n");
        }
      for (i = order_pos - 1; i >= 0; i--)
        if (order[i]->output)
          fprintf (stderr, "CGE %d %s\\n", order[i]->uid,
                   IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (order[i]->decl)));
    }
'''
assert s.count(a) == 1
s = s.replace(a, b)
open(p, "w").write(s)
PY
CMD=$( (make -n -W "$SRC/cgraphunit.c" cgraphunit.o 2>/dev/null || true) | grep -F "$SRC/cgraphunit.c -o cgraphunit.o" | head -1 || true)
[ -n "$CMD" ] || { echo "no compile command"; exit 1; }
CMD=${CMD//"$SRC/cgraphunit.c"/trace/cgraphunit.c}
rm -f cgraphunit.o
eval "$CMD"
make cc1plus >/tmp/cgo-make.log 2>&1 || { tail -20 /tmp/cgo-make.log; exit 1; }
echo built $T/gcc/cc1plus
