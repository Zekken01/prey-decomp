"""Move late-emitted function definitions further down one translation unit.

Apple GCC 4.0 analyses functions newest-defined first, and when several
callers inline the same helper, the caller processed last keeps the helper's
master copy; the others get clones with late call-graph uids and are emitted
late. So a function the binary emits earlier than we do can often be fixed by
defining it *after* the other callers of the helpers it inlines
(snd_system.cpp: SoundReloadSounds_f after TestSound_f fixed 7 functions).

usage: python -I tools/ordmove.py engine|game <rel.cpp> [max_targets]

For each function we emit later than the binary does, try moving its
definition to just after each later definition (sampled, always including
the last one). A move is kept when the matching-function count rises, or
stays equal while emission-order inversions drop. A move that would break
compilation (use before declaration) is skipped. The file is left in its best
state; nothing is committed.
"""
import os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ordsearch import (ROOT, load_syms, demangle, split_lines, write_lines,
                       span, move_after, score)


def defs_in_order(L, names):
    out = []
    for mangled, n in names.items():
        sp = span(L, n)
        if sp:
            out.append((sp[0], mangled, n))
    return [x[1:] for x in sorted(out)]


def main():
    mod, rel = sys.argv[1], sys.argv[2]
    limit = int(sys.argv[3]) if len(sys.argv) > 3 else 20
    cfg, orig = ("PREY", "orig/PREY_i386") if mod == "engine" else ("game", "orig/game_i386.so")
    sym = load_syms(cfg)
    path = os.path.join(ROOT, "src", "game", rel)
    best, order = score(mod, rel, cfg, orig, sym)
    if best is None:
        sys.exit("baseline compile failed")
    print("baseline", best, flush=True)
    tried = set()
    for _ in range(limit):
        names = demangle(order)
        srt = sorted(order, key=lambda n: sym[n])
        opos = {n: i for i, n in enumerate(srt)}
        # functions emitted later than in the binary, worst first
        late = sorted((n for i, n in enumerate(order) if n in names and i > opos[n] and n not in tried),
                      key=lambda n: opos[n] - order.index(n))
        if not late:
            break
        f = late[0]; tried.add(f)
        L0, crlf = split_lines(path)
        defs = defs_in_order(L0, names)
        idx = [i for i, (m, _) in enumerate(defs) if m == f]
        if not idx:
            continue
        later = defs[idx[0] + 1:]
        if not later:
            continue
        step = max(1, len(later) // 8)
        cands = sorted(set(list(range(0, len(later), step)) + [len(later) - 1]))
        got = None
        for c in cands:
            N = move_after(L0, names[f], later[c][1])
            if N is None:
                continue
            write_lines(path, N, crlf)
            sc, o2 = score(mod, rel, cfg, orig, sym)
            if sc is not None and sc > best:
                best, order, got = sc, o2, later[c][1]
                L_best = N
        if got:
            write_lines(path, L_best, crlf)
            print("keep", names[f], "after", got, best, flush=True)
        else:
            write_lines(path, L0, crlf)
            print("no gain", names[f], flush=True)
    score(mod, rel, cfg, orig, sym)
    print("final", best, flush=True)


if __name__ == "__main__":
    main()
