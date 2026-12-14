"""Try hoisting loop-counter declarations out of `for` statements.

Prey's own code (and much of Doom 3) declares loop counters once at the top
of a function and reuses them; the C++ style `for ( int i = 0; ...)` gives
each loop its own variable, which changes stack-slot and register choices.
For every DIFF function given, this tries:
  - all `for ( <type> x = ...` counters declared once at the top, and
  - each counter name on its own,
compiles the file, and keeps a variant only if the file's matching-function
count rises (or stays equal while the function's diff shrinks).

usage: python -I tools/hoist.py engine|game <rel.cpp> [symbol ...]
       (no symbols: every DIFF function of that file in config/<module>/status.txt)
The source is left in its best state; nothing is committed.
"""
import os, re, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ordsearch as o  # noqa: E402

FOR = re.compile(r'for\s*\(\s*((?:unsigned\s+|const\s+)?(?:int|float|short|char|long|size_t))\s+(\w+)\s*=')


def file_score(mod, rel, cfg, orig):
    r = o.run([o.BASH, "tools/one.sh", mod, rel])
    obj = os.path.join(o.ROOT, "build", mod, os.path.splitext(rel)[0] + ".o")
    if r.returncode != 0 or not os.path.exists(obj):
        return None, obj
    cmp = o.run([sys.executable, "tools/compare.py", obj, orig]).stdout.strip().split("\n")
    m = re.search(r'(\d+) match', cmp[-1])
    if re.search(r'([1-9]\d*) not in original', cmp[-1]):
        return None, obj
    return (int(m.group(1)) if m else -1), obj


def func_diff(obj, orig, sym):
    out = o.run([sys.executable, "-I", "tools/ndiff.py", obj, orig, sym, "0"]).stdout
    return sum(1 for l in out.splitlines() if l[:1] in "+-" and not l.startswith(("---", "+++")))


def variants(L, b, e):
    body = L[b:e + 1]
    found = {}
    for k, line in enumerate(body):
        for m in FOR.finditer(line):
            found.setdefault(m.group(2), m.group(1))
    if not found:
        return []
    # opening brace of the function body
    h = next((k for k in range(b, e + 1) if L[k].rstrip().endswith("{")), None)
    if h is None:
        return []
    out = []
    names = list(found)
    sets = [names] + ([[n] for n in names] if len(names) > 1 else [])
    for group in sets:
        M = list(L)
        for k in range(h + 1, e + 1):
            for n in group:
                M[k] = re.sub(r'for\s*\(\s*(?:unsigned\s+|const\s+)?(?:int|float|short|char|long|size_t)\s+' + n + r'\s*=',
                              'for ( ' + n + ' =', M[k])
        decl = ["\t" + found[n] + " " + n + ";" for n in group]
        M = M[:h + 1] + decl + M[h + 1:]
        out.append((",".join(group), M))
    return out


def main():
    mod, rel = sys.argv[1], sys.argv[2]
    cfg, orig = ("PREY", "orig/PREY_i386") if mod == "engine" else ("game", "orig/game_i386.so")
    syms = sys.argv[3:]
    path = os.path.join(o.ROOT, "src", "game", rel)
    base, obj = file_score(mod, rel, cfg, orig)
    if base is None:
        sys.exit("baseline compile failed")
    if not syms:
        cmp = o.run([sys.executable, "tools/compare.py", obj, orig]).stdout
        syms = [l.split()[1] for l in cmp.splitlines() if l.startswith("DIFF") and "static_init" not in l]
    print("baseline", base, flush=True)
    names = o.demangle(syms)
    for sym in syms:
        if sym not in names:
            continue
        L, crlf = o.split_lines(path)
        sp = o.span(L, names[sym])
        if not sp:
            continue
        file_score(mod, rel, cfg, orig)  # the object must reflect the current source
        d0 = func_diff(obj, orig, sym)
        best = None
        for label, M in variants(L, *sp):
            o.write_lines(path, M, crlf)
            sc, _ = file_score(mod, rel, cfg, orig)
            d = func_diff(obj, orig, sym) if sc is not None else None
            if sc is not None and (sc > base or (sc == base and d < d0)) and (best is None or (sc, -d) > (best[0], -best[1])):
                best = (sc, d, label, M)
            o.write_lines(path, L, crlf)
        if best:
            o.write_lines(path, best[3], crlf)
            base, d0 = best[0], best[1]
            print("keep", names[sym], best[2], "->", base, "diff", d0, flush=True)
    file_score(mod, rel, cfg, orig)
    print("final", base, flush=True)


if __name__ == "__main__":
    main()
