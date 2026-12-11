"""For one source file, find which DIFF functions match the original when the
peephole2 scratch rotation (search_ofs, see tools/peep2.py) is forced to a
given value at the start of the function.

Seven compiles with the tracing cc1plus (toolchain/06-trace-build.sh): in
compile k every DIFF function starts at search_ofs k. A function that matches
for some k has the right source; its differences come from the rotation state
it inherits. A function that matches for no k has a difference of its own.

The trace of the normal compile (no forcing) gives each function's actual
starting state, so the report also shows where the inherited state first
goes wrong.

Usage (Git Bash):
  python -I tools/peepscan.py engine|game <path under src/game>
"""
import collections
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASH = r"C:\Program Files\Git\usr\bin\bash.exe"


# Distinct starting values of search_ofs. It indexes reg_alloc_order, which
# x86_order_regs_for_local_alloc builds as: 0 ax, 1 dx, 2 cx, 3 sp and 4-11
# the REX registers (never chosen), 12 bx, 13 si, 14 di, 15 bp, 16-47 SSE,
# x87 and MMX (never chosen for "r"), then 48-52 padded with 0 (ax again).
STARTS = [0, 1, 2, 3, 13, 14, 15, 16, 49, 50, 51, 52]


def run_trace(mod, rel, force="", tag=""):
    subprocess.run([BASH, os.path.join(ROOT, "tools", "trace.sh"), mod, rel, force, tag],
                   capture_output=True, text=True, cwd=ROOT)
    base = os.path.join(ROOT, "build", mod, os.path.splitext(rel)[0])
    return base + ".trace" + tag + ".o", base + tag + ".peep2"


def ndiff(obj, orig, sym):
    out = subprocess.run(["python", "-I", os.path.join(ROOT, "tools", "ndiff.py"), obj, orig, sym, "0"],
                         capture_output=True, text=True).stdout
    return sum(1 for l in out.splitlines() if l[:1] in "+-" and not l.startswith(("---", "+++")))


def main():
    mod, rel = sys.argv[1], sys.argv[2]
    orig = os.path.join(ROOT, "orig", "game_i386.so" if mod == "game" else "PREY_i386")
    listing = os.path.join(ROOT, "build", mod, "_list.txt")
    key = rel.replace("/", "\\")[:-4] + ".s"
    status = {}
    for line in open(listing, encoding="utf-8", errors="replace"):
        f = line.split()
        if len(f) >= 3 and f[1] == key:
            status[f[2]] = f[0]
    diffs = [s for s, st in status.items() if st == "DIFF" and "static_initialization" not in s]
    if not diffs:
        print("no DIFF functions")
        return
    # normal compile: compile order and starting state
    obj, tr = run_trace(mod, rel)
    order, picks = [], collections.defaultdict(list)
    for line in open(tr):
        f = line.split()
        if f[0] != "PEEP2":
            continue
        s = "_" + f[1]
        if s not in picks:
            order.append(s)
        picks[s].append(f[2])
    base = {s: ndiff(obj, orig, s) for s in diffs}
    hits = collections.defaultdict(list)

    def one(k):
        force = ",".join(s[1:] + "=" + str(k) for s in diffs)
        obj, _ = run_trace(mod, rel, force, "_k%d" % k)
        return k, [s for s in diffs if ndiff(obj, orig, s) == 0]

    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(6) as ex:
        for k, ok in ex.map(one, STARTS):
            for s in ok:
                hits[s].append(k)
    # report in compile order; functions with no picks go last
    seen = set(order)
    rest = [s for s in diffs if s not in seen]
    print(f"{'status':8s} {'base':>4s} {'forced-ok':10s} picks / symbol")
    for s in order + rest:
        st = status.get(s, "-")
        if st not in ("DIFF", "MISSING"):
            continue
        ok = ",".join(map(str, hits.get(s, []))) or "-"
        b = base.get(s, "")
        print(f"{st:8s} {b!s:>4s} {ok:10s} [{' '.join(picks.get(s, []))}] {s[:90]}")


if __name__ == "__main__":
    main()
