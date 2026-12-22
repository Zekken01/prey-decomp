#!/bin/bash
# Build a tracing copy of cc1plus (build 5363) at /opt/build/gcc-5363t.
# The copy prints every peephole2 scratch-register pick to stderr when
# PEEP2_TRACE is set:
#   PEEP2 <function> <regno> <next search_ofs>   a register was found
#   PEEP2 <function> FAIL        none free; search_ofs reset to 0
# peep2_find_free_register keeps a static search_ofs for the whole
# translation unit, so these lines show where two compiles diverge.
# The source tree and the normal build are not changed.
# Runs inside the prey-decomp distro.
set -euo pipefail
SRC=/opt/src/gcc-5363/gcc
B=/opt/build/gcc-5363
T=/opt/build/gcc-5363t
[ -d "$T" ] || cp -a "$B" "$T"
cd "$T/gcc"
mkdir -p trace
python3 - "$SRC/recog.c" trace/recog.c <<'EOF'
import sys
s = open(sys.argv[1]).read()
a = '''	  search_ofs = raw_regno;

	  return gen_rtx_REG (mode, regno);'''
b = '''	  search_ofs = raw_regno;

	  if (getenv ("PEEP2_TRACE"))
	    fprintf (stderr, "PEEP2 %s %d %d\\n", IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (current_function_decl)), regno, raw_regno);
	  return gen_rtx_REG (mode, regno);'''
assert s.count(a) == 1
s = s.replace(a, b)
# PEEP2_FORCE="mangled=ofs,mangled=ofs": set search_ofs when that
# function makes its first pick (diagnostic only).
a = '''  cl = (class_str[0] == 'r' ? GENERAL_REGS'''
b = '''  {
    static const char *last_fn;
    const char *fn = current_function_decl
      ? IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (current_function_decl)) : "";
    if (fn != last_fn)
      {
	const char *f = getenv ("PEEP2_FORCE");
	size_t n = strlen (fn);
	last_fn = fn;
	while (f && *f)
	  {
	    if (strncmp (f, fn, n) == 0 && f[n] == '=')
	      {
		search_ofs = atoi (f + n + 1);
		if (getenv ("PEEP2_TRACE"))
		  fprintf (stderr, "PEEP2FORCE %s %d\\n", fn, search_ofs);
		break;
	      }
	    f = strchr (f, ',');
	    if (f)
	      f++;
	  }
      }
  }
  cl = (class_str[0] == 'r' ? GENERAL_REGS'''
assert s.count(a) == 1
s = s.replace(a, b)
a = '''  search_ofs = 0;
  return NULL_RTX;
}'''
b = '''  search_ofs = 0;
  if (getenv ("PEEP2_TRACE"))
    fprintf (stderr, "PEEP2 %s FAIL\\n", IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (current_function_decl)));
  return NULL_RTX;
}'''
assert s.count(a) == 1
s = s.replace(a, b)
open(sys.argv[2], "w").write(s)
EOF
# Same compile command make uses for recog.o, on the patched copy.
CMD=$( (make -n -W "$SRC/recog.c" recog.o 2>/dev/null || true) | grep -F "$SRC/recog.c -o recog.o" | head -1 || true)
[ -n "$CMD" ] || { echo "no compile command"; exit 1; }
CMD=${CMD//"$SRC/recog.c"/trace/recog.c}
echo "$CMD"
rm -f recog.o
eval "$CMD"
make cc1plus
ls -la cc1plus
