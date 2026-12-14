"""Randomized search for a source definition order that reproduces the
original emission order of one translation unit.

ordsearch.py only tries moving a function next to its original neighbour and
keeps strict improvements. Inline-clone effects often need several moves
before the order improves, so this tries random moves, accepts sideways steps
(same score), and keeps the best state seen.

usage: python -I tools/anneal.py engine|game <rel.cpp> [iterations] [seed]

Score: (matching functions, -inversions, -displacement), higher is better.
The source file is left in the best state found; nothing is committed.
"""
import os, random, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ordsearch as o


def main():
    mod, rel = sys.argv[1], sys.argv[2]
    iters = int(sys.argv[3]) if len(sys.argv) > 3 else 200
    random.seed(int(sys.argv[4]) if len(sys.argv) > 4 else 1)
    cfg, orig = ("PREY", "orig/PREY_i386") if mod == "engine" else ("game", "orig/game_i386.so")
    sym = o.load_syms(cfg)
    path = os.path.join(o.ROOT, "src", "game", rel)
    best, order = o.score(mod, rel, cfg, orig, sym)
    if best is None:
        sys.exit("baseline compile failed")
    print("baseline", best, flush=True)
    names = o.demangle(order)
    L0, crlf = o.split_lines(path)
    movable = [d for d in names.values() if o.span(L0, d)]
    cur_L, cur = L0, best
    best_L = L0
    for it in range(iters):
        a, b = random.sample(movable, 2)
        how = random.choice((o.move_after, o.move_before))
        N = how(cur_L, a, b)
        if N is None:
            continue
        o.write_lines(path, N, crlf)
        sc, _ = o.score(mod, rel, cfg, orig, sym)
        if sc is None:
            continue
        if sc >= cur:
            cur_L, cur = N, sc
            if sc > best:
                best, best_L = sc, N
                print("it", it, "best", best, a, how.__name__, b, flush=True)
    o.write_lines(path, best_L, crlf)
    o.score(mod, rel, cfg, orig, sym)
    print("final", best, flush=True)


if __name__ == "__main__":
    main()
