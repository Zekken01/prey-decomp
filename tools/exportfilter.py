"""Keep the names of an exported-symbols list that the objects define.

The original engine exports some unwind (.eh) symbols; an object linked
from the original's instructions (asmfallback.py) can lack one, and classic
ld refuses a list naming a symbol no object defines.
usage: exportfilter.py exports.txt filelist.txt out.txt
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO


def main(argv):
    names, have = [l.strip() for l in open(argv[1]) if l.strip()], set()
    for line in open(argv[2]):
        p = line.strip()
        if not p:
            continue
        if p.startswith("/mnt/") and os.name == "nt":
            p = p[5].upper() + ":" + p[6:]
        # section and absolute definitions (an unwind symbol `X.eh = 0`)
        have.update(s.name for s in MachO(p).symbols
                    if not (s.type & 0xe0) and (s.type & 0x1) and (s.type & 0xe) in (0x2, 0xe))
    keep = [n for n in names if n in have or not n.endswith(".eh")]
    open(argv[3], "w", newline="\n").write("\n".join(keep) + "\n")
    print("exportfilter: %d of %d names" % (len(keep), len(names)))


if __name__ == "__main__":
    main(sys.argv)
