"""Dump the function list and translation-unit anchors of an original binary.

Usage:
    python tools/split.py orig/PREY_i386 config/PREY
    python tools/split.py orig/game_i386.so config/game

Writes into the config directory:
    symbols.txt   one line per function: address size section name
    anchors.txt   static-initializer symbols in address order; each marks
                  one translation unit (GCC names it after the unit's first
                  global), so their order approximates link order
Prints a coverage check: the functions must tile each code section exactly.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO  # noqa: E402

CODE_SECTIONS = ("__text", "__textcoal_nt", "__StaticInit")


def main(binary, outdir):
    m = MachO(binary)
    os.makedirs(outdir, exist_ok=True)

    print(f"{os.path.basename(binary)}: {len(m.symbols)} symbols, {len(m.sections)} sections")
    funcs = []
    for name in CODE_SECTIONS:
        sect = m.section(name)
        if sect is None:
            continue
        fs = m.functions(name)
        covered = sum(f.size for f in fs)
        head = (fs[0].addr - sect.addr) if fs else sect.size
        status = "ok" if covered + head == sect.size else "GAP"
        print(f"  {name:14} {sect.addr:#010x} size {sect.size:#9x}  functions {len(fs):6}  "
              f"unnamed head {head:#x}  coverage {status}")
        funcs += fs

    with open(os.path.join(outdir, "symbols.txt"), "w", newline="\n") as f:
        f.write("# address size section name [aliases]\n")
        for fn in sorted(funcs, key=lambda x: x.addr):
            alias = (" " + " ".join(fn.aliases)) if fn.aliases else ""
            f.write(f"{fn.addr:08x} {fn.size:6x} {fn.section} {fn.name}{alias}\n")

    anchors = sorted(
        (s for s in m.symbols if s.defined and s.name.startswith("__GLOBAL__I_") and not s.name.endswith(".eh")),
        key=lambda s: s.value,
    )
    with open(os.path.join(outdir, "anchors.txt"), "w", newline="\n") as f:
        f.write("# address  static-init symbol (one per translation unit, in link order)\n")
        for s in anchors:
            f.write(f"{s.value:08x} {s.name}\n")
    print(f"  wrote {len(funcs)} functions, {len(anchors)} translation-unit anchors to {outdir}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
