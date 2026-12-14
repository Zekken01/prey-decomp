#!/bin/bash
# Build a debug copy of cc1plus (build 5363) that prints the fibheap key of
# each candidate in the "Deciding on smaller functions" log. The matching
# compiler in /opt/build/gcc-5363 is not touched.
set -euo pipefail
SRC=/opt/src/gcc-5363/gcc
DBG=/opt/build/gcc-5363-dbg
rm -rf "$DBG"; cp -a /opt/build/gcc-5363 "$DBG"
cd "$DBG/gcc"
python3 - "$SRC/cgraphunit.c" cgraphunit_dbg.c <<'PY'
import sys
s=open(sys.argv[1],encoding="latin1").read()
a="""  while (overall_insns <= max_insns && (node = fibheap_extract_min (heap)))
    {
      struct cgraph_edge *e, *next;
      int old_insns = overall_insns;
"""
b="""  while (overall_insns <= max_insns
	 && (dbg_key = fibheap_empty (heap) ? 0 : (long) fibheap_min_key (heap),
	     node = fibheap_extract_min (heap)))
    {
      struct cgraph_edge *e, *next;
      int old_insns = overall_insns;
      if (cgraph_dump_file)
	fprintf (cgraph_dump_file, "\\nKEY %ld uid %d", dbg_key, node->uid);
"""
assert s.count(a)==1; s=s.replace(a,b)
a="""      heap_node[node->uid] =
	fibheap_insert (heap, cgraph_estimate_growth (node), node);
"""
b=a+"""      if (cgraph_dump_file)
	fprintf (cgraph_dump_file, "KEYINS %d uid %d %s\\n",
		 cgraph_estimate_growth (node), node->uid, cgraph_node_name (node));
"""
assert s.count(a)==1; s=s.replace(a,b)
a="static void cgraph_decide_inlining_incrementally (struct cgraph_node *);\n"
assert s.count(a)==1; s=s.replace(a,a+"static long dbg_key;\n")
open(sys.argv[2],"w",encoding="latin1").write(s)
PY
gcc-4.8 -m32 -D_FILE_OFFSET_BITS=64 -c -g -DIN_GCC -DCROSS_COMPILE -DHAVE_CONFIG_H -I. -I"$SRC" -I"$SRC/." -I"$SRC/../include" -I"$SRC/../libcpp/include" cgraphunit_dbg.c -o cgraphunit.o
make cc1plus 2>&1 | tail -3
ls -la cc1plus
