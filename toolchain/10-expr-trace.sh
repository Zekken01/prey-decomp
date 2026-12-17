#!/bin/bash
# Add store-address tracing to the tracing cc1 at /opt/build/gcc-5363t.
# With EXPR_TRACE set, expand_assignment prints, for every store with a
# variable offset, what decides whether the constant part of the address is
# folded in before the offset (MEM_ALIGN of the base against the mode's
# alignment):
#   EXA <MEM_ALIGN> <mode alignment> <bitpos> <bitsize> <base mode> <tree code of base>
# The source tree and the normal build are not changed.
set -euo pipefail
SRC=/opt/src/gcc-5363/gcc
T=/opt/build/gcc-5363t
cd "$T/gcc"
mkdir -p trace
cp "$SRC/expr.c" trace/expr.c
python3 - trace/expr.c <<'PY'
import sys
p = sys.argv[1]; s = open(p).read()
a = '''	  /* A constant address in TO_RTX can have VOIDmode, we must not try
	     to call force_reg for that case.  Avoid that case.  */
'''
b = '''	  if (getenv ("EXPR_TRACE"))
	    fprintf (stderr, "EXA %u %u %ld %ld %s %s\\n",
		     MEM_P (to_rtx) ? MEM_ALIGN (to_rtx) : 0,
		     GET_MODE_ALIGNMENT (mode1), (long) bitpos, (long) bitsize,
		     GET_MODE_NAME (GET_MODE (to_rtx)),
		     tree_code_name[TREE_CODE (tem)]);
	  if (getenv ("EXPR_TRACE"))
	    {
	      fprintf (stderr, "EXO ");
	      print_inline_rtx (stderr, offset_rtx, 4);
	      fprintf (stderr, "\\nEXT ");
	      print_generic_expr (stderr, offset, 0);
	      fprintf (stderr, "\\n");
	    }
''' + a
assert s.count(a) == 1
s = s.replace(a, b)
open(p, "w").write(s)
PY
CMD=$( (make -n -W "$SRC/expr.c" expr.o 2>/dev/null || true) | grep -F "$SRC/expr.c -o expr.o" | head -1 || true)
[ -n "$CMD" ] || { echo "no compile command"; exit 1; }
CMD=${CMD//"$SRC/expr.c"/trace/expr.c}
rm -f expr.o
eval "$CMD"
make cc1 >/tmp/exa-make.log 2>&1 || { tail -20 /tmp/exa-make.log; exit 1; }
echo built $T/gcc/cc1
