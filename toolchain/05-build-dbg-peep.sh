#!/bin/bash
# Add a trace of peephole2 scratch-register picks to the debug cc1plus built
# by 04-build-dbg.sh. Every call of peep2_find_free_register appends one line
# to /tmp/peepdbg.log: function, search offset before the call, register
# picked (-1 when none was free). The matching compiler is not touched.
set -euo pipefail
SRC=/opt/src/gcc-5363/gcc
DBG=/opt/build/gcc-5363-dbg
cd "$DBG/gcc"
python3 - "$SRC/recog.c" recog_dbg.c <<'PY'
import sys
s=open(sys.argv[1],encoding="latin1").read()
a="""	  /* Start the next search with the next register.  */
	  if (++raw_regno >= FIRST_PSEUDO_REGISTER)
	    raw_regno = 0;
"""
b="""	  {
	    FILE *dbgf = fopen ("/tmp/peepdbg.log", "a");
	    if (dbgf)
	      {
		fprintf (dbgf, "%s ofs %d pick %d uid %d\\n", current_function_name (),
			 search_ofs, regno, INSN_UID (peep2_insn_data[peep2_current].insn));
		fclose (dbgf);
	      }
	  }
"""
assert s.count(a)==1; s=s.replace(a,b+a)
a="""  search_ofs = 0;
  return NULL_RTX;
"""
if s.count(a)==1:
    s=s.replace(a,"""  {
    FILE *dbgf = fopen ("/tmp/peepdbg.log", "a");
    if (dbgf)
      {
	fprintf (dbgf, "%s ofs %d pick -1\\n", current_function_name (), search_ofs);
	fclose (dbgf);
      }
  }
"""+a)
open(sys.argv[2],"w",encoding="latin1").write(s)
PY
gcc-4.8 -m32 -D_FILE_OFFSET_BITS=64 -c -g -DIN_GCC -DCROSS_COMPILE -DHAVE_CONFIG_H -I. -I"$SRC" -I"$SRC/." -I"$SRC/../include" -I"$SRC/../libcpp/include" recog_dbg.c -o recog.o
make cc1plus 2>&1 | tail -3
ls -la cc1plus
