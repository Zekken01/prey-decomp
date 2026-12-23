#!/bin/bash
# Add stack-slot tracing to the tracing cc1plus at /opt/build/gcc-5363t
# (after 06-trace-build.sh and 07-cg-trace-build.sh).
# With SV_TRACE set, expand_used_vars prints to stderr for every function:
#   SVF <n> <frame phase> <function>
#   SVB <block> <parent block>                 the BLOCK tree, 0 = no block
#   SV <i> <size> <align> <block> <artificial> <inlined> <offset> <name> <uid>
#   SVC <i> <conflicting j < i> ...
# in the order the variables enter the sort.  tools/slotsolve.py replays the sort
# and the packing from this and searches for a declaration order that gives the
# original's slots.  The source tree and the normal build are not changed.
set -euo pipefail
SRC=/opt/src/gcc-5363/gcc
T=/opt/build/gcc-5363t
[ -d "$T/gcc/trace" ] || { echo "run 07-cg-trace-build.sh first"; exit 1; }
cd "$T/gcc"
python3 - "$SRC/cfgexpand.c" trace/cfgexpand.c <<'PY'
import sys
s = open(sys.argv[1]).read()
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a)
    s = s.replace(a, b)
rep('''/* Accumulate DECL into STACK_VARS.  */
''', '''static int svt_block, svt_blocks;
static int svt_of[65536];

/* Accumulate DECL into STACK_VARS.  */
''')
rep('''  stack_vars[stack_vars_num].decl = decl;
''', '''  stack_vars[stack_vars_num].decl = decl;
  if (stack_vars_num < 65536)
    svt_of[stack_vars_num] = svt_block;
''')
rep('''  size_t i, j, old_sv_num, this_sv_num, new_sv_num;
  tree t;

  old_sv_num = toplevel ? 0 : stack_vars_num;
''', '''  size_t i, j, old_sv_num, this_sv_num, new_sv_num;
  tree t;
  int svt_parent = svt_block, svt_me = ++svt_blocks;

  if (getenv ("SV_TRACE"))
    fprintf (stderr, "SVB %d %d\\n", svt_me, svt_parent);
  svt_block = svt_me;
  old_sv_num = toplevel ? 0 : stack_vars_num;
''')
rep('''    expand_used_vars_for_block (t, false);

''', '''    expand_used_vars_for_block (t, false);
  svt_block = svt_parent;

''')
rep('''  tree t, outer_block = DECL_INITIAL (current_function_decl);

  /* Compute the phase''', '''  tree t, outer_block = DECL_INITIAL (current_function_decl);

  svt_block = svt_blocks = 0;
  /* Compute the phase''')
rep('''      /* Assign rtl to each variable based on these partitions.  */
      expand_stack_vars ();
''', '''      if (getenv ("SV_TRACE"))
	{
	  size_t a, b;
	  fprintf (stderr, "SVF %lu %d %d %s\\n", (unsigned long) stack_vars_num,
		   (int) frame_phase, (int) frame_offset,
		   IDENTIFIER_POINTER (DECL_ASSEMBLER_NAME (current_function_decl)));
	  for (a = 0; a < stack_vars_num; ++a)
	    {
	      tree d = stack_vars[a].decl;
	      fprintf (stderr, "SVC %lu", (unsigned long) a);
	      for (b = 0; b < a; ++b)
		if (svt_conf0[triangular_index (a, b)])
		  fprintf (stderr, " %lu", (unsigned long) b);
	      fprintf (stderr, "\\n");
	    }
	}
      /* Assign rtl to each variable based on these partitions.  */
      expand_stack_vars ();
      if (getenv ("SV_TRACE"))
	{
	  size_t a;
	  for (a = 0; a < stack_vars_num; ++a)
	    {
	      tree d = stack_vars[a].decl;
	      rtx x = XEXP (DECL_RTL (d), 0);
	      int off = GET_CODE (x) == PLUS ? (int) INTVAL (XEXP (x, 1)) : 0;
	      fprintf (stderr, "SV %lu %d %d %d %d %d %d %s %d\\n", (unsigned long) a,
		       (int) tree_low_cst (DECL_SIZE_UNIT (d), 1),
		       (int) get_decl_align_unit (d) , svt_of[a],
		       DECL_ARTIFICIAL (d) ? 1 : 0,
		       DECL_ABSTRACT_ORIGIN (d) && DECL_ORIGIN (d) != d ? 1 : 0, off,
		       DECL_NAME (d) ? IDENTIFIER_POINTER (DECL_NAME (d)) : "-",
		       (int) DECL_UID (d));
	    }
	  fprintf (stderr, "SVE\\n");
	}
''')
# the packing merges conflicts, so keep the graph as it was before it
rep('''      partition_stack_vars ();
''', '''      svt_conf0 = XRESIZEVEC (bool, svt_conf0, stack_vars_conflict_alloc);
      memcpy (svt_conf0, stack_vars_conflict,
	      stack_vars_conflict_alloc * sizeof (bool));
      {
	size_t a;
	for (a = 0; a < stack_vars_num && a < 65536; ++a)
	  svt_align[a] = stack_vars[a].alignb;
      }
      partition_stack_vars ();
''')
rep('''static int svt_block, svt_blocks;
''', '''static int svt_block, svt_blocks;
static bool *svt_conf0;
static int svt_align[65536];
''')
s = s.replace('''	      tree d = stack_vars[a].decl;
	      fprintf (stderr, "SVC''', '''	      fprintf (stderr, "SVC''')
# alignment before expand_one_stack_var_at raises DECL_ALIGN
s = s.replace("(int) get_decl_align_unit (d) , svt_of[a],", "svt_align[a], svt_of[a],")
open(sys.argv[2], "w").write(s)
PY
CMD=$( (make -n -W "$SRC/cfgexpand.c" cfgexpand.o 2>/dev/null || true) | grep -F "$SRC/cfgexpand.c -o cfgexpand.o" | head -1 || true)
[ -n "$CMD" ] || { echo "no compile command"; exit 1; }
CMD=${CMD//"$SRC/cfgexpand.c"/trace/cfgexpand.c}
rm -f cfgexpand.o
eval "$CMD"
make cc1plus >/tmp/svt-make.log 2>&1 || { tail -20 /tmp/svt-make.log; exit 1; }
echo built $T/gcc/cc1plus
