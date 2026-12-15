"""Order a module's objects the way the original binary laid them out.

The linker places each object's __text in command-line order, so sorting
objects by the original address of their own __text functions recovers the
link order. Objects with no __text function that the original has are listed
last, in path order.

Usage: python tools/linkorder.py <build dir> <original binary> <build_list.txt> [out.txt]

Only objects of sources named in build_list.txt are considered, so leftover
experiment objects in the build directory are ignored.
"""
import glob
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO


def _unique(orig, sect):
    """Names defined once in one original section, mapped to their address."""
    seen = {}
    for s in orig.symbols:
        if s.defined and sect is not None and s.sect == sect.index:
            seen.setdefault(s.name, []).append(s.value)
    return {n: v[0] for n, v in seen.items() if len(v) == 1}


def _first(m, sectname, where):
    sect = m.section(sectname)
    if sect is None:
        return None
    addrs = [where[s.name] for s in m.symbols
             if s.defined and s.sect == sect.index and s.name in where]
    return min(addrs) if addrs else None


def order(build, orig_path, build_list):
    with open(build_list) as f:
        wanted = {os.path.splitext(l.strip())[0] + ".o" for l in f if l.strip()}
    orig = MachO(orig_path)
    text_at = _unique(orig, orig.section("__text"))
    init_at = _unique(orig, orig.section("__StaticInit"))
    placed, unplaced, rest = [], [], []
    for obj in sorted(glob.glob(os.path.join(build, "**", "*.o"), recursive=True)):
        rel = os.path.relpath(obj, build).replace(os.sep, "/")
        if rel not in wanted:
            continue
        m = MachO(obj)
        t = _first(m, "__text", text_at)
        i = _first(m, "__StaticInit", init_at)
        if t is not None:
            placed.append((t, i, rel))
        elif i is not None:
            unplaced.append((i, rel))
        else:
            rest.append(rel)
    placed.sort()
    out = [(t, i, rel) for t, i, rel in placed]
    # An object with static initialisers but no __text of its own goes after
    # the last object whose initialiser comes before its own.
    for i, rel in sorted(unplaced):
        at = 0
        for k, (_, oi, _) in enumerate(out):
            if oi is not None and oi < i:
                at = k + 1
        out.insert(at, (None, i, rel))
    return [rel for _, _, rel in out] + sorted(rest)


def main(argv):
    if len(argv) not in (4, 5):
        sys.exit(__doc__)
    objs = order(argv[1], argv[2], argv[3])
    text = "\n".join(objs) + "\n"
    if len(argv) == 5:
        with open(argv[4], "w", newline="\n") as f:
            f.write(text)
    else:
        sys.stdout.write(text)


if __name__ == "__main__":
    main(sys.argv)
