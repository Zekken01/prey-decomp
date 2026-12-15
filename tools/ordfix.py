"""Search definition moves that make one file's emission order the original's.

compare.py scores each function on its own, so a file can match every
function yet emit them in a different order. The linked binary then differs
(addresses, unwind entries, string order). This tries moving each function
that sits out of place before or after the definitions near it (both
directions, within --reach definitions) and keeps a move when no function
stops matching and emission-order inversions or displacement drop. Repeats
until a pass keeps nothing. The file is left in its best state; nothing is
committed.

usage: python -I tools/ordfix.py engine|game <rel.cpp> [reach]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ordsearch import (ROOT, load_syms, demangle, split_lines, write_lines,
                       span, move_after, move_before, score)


def defs(L, names):
    out = []
    for mangled, n in names.items():
        sp = span(L, n)
        if sp:
            out.append((sp[0], n))
    return [n for _, n in sorted(out)]


def main():
    mod, rel = sys.argv[1], sys.argv[2]
    reach = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    cfg, orig = ("PREY", "orig/PREY_i386") if mod == "engine" else ("game", "orig/game_i386.so")
    sym = load_syms(cfg)
    path = os.path.join(ROOT, "src", "game", rel)
    L, crlf = split_lines(path)
    best, order = score(mod, rel, cfg, orig, sym)
    if best is None:
        sys.exit("baseline compile failed")
    print("baseline", best, flush=True)
    names = demangle(order)
    try:
        while best[1] < 0:
            kept = False
            ranked = sorted(order, key=lambda n: sym[n])
            # functions emitted away from their place in the original
            out = [m for i, m in enumerate(order) if ranked[i] != m and m in names]
            for m in out:
                d = defs(L, names)
                n = names[m]
                if n not in d:
                    continue
                k = d.index(n)
                for j in range(max(0, k - reach), min(len(d), k + reach + 1)):
                    if j == k:
                        continue
                    for mv in (move_before, move_after):
                        M = mv(L, n, d[j])
                        if M is None:
                            continue
                        write_lines(path, M, crlf)
                        s, o2 = score(mod, rel, cfg, orig, sym)
                        if s is not None and s[0] >= best[0] and s > best:
                            print("keep", n, mv.__name__, d[j], s, flush=True)
                            L, best, order, kept = M, s, o2, True
                            break
                        write_lines(path, L, crlf)
                    if kept:
                        break
                if kept:
                    break
            if not kept:
                break
    finally:
        write_lines(path, L, crlf)
    print("final", best, flush=True)


if __name__ == "__main__":
    main()
