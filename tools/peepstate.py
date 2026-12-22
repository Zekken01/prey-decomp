"""Scratch-register state each function of a file needs, and leaves behind.

The peephole2 pass keeps its place in the register list (search_ofs) from one
function to the next, in emission order. For every function of one source file
this compiles the file with that place forced to each useful value
(tracing cc1plus, toolchain/06-trace-build.sh). A place is written as the
register the next search looks at first: a d c b S D p for eax edx ecx ebx esi
edi ebp, then 1 to 5 for the spare entries at the end of GCC's list, which are
all eax. Printed, in our emission order:
  need  the starting places that give the original's code ("any" if it never
        matters, "-" if none does, "?" for functions the original merged from
        another object, whose place in this file is unknown)
  exit  the place left behind for each start in that order; adcbSDp12345 means the
        function picks nothing, one repeated letter that it always ends there
  ours  the place our build enters with
A function whose "ours" is not in "need" is entered in the wrong state: the
function emitted before it in the original is a different one.

Usage: python -I tools/peepstate.py engine|game <path under src/game>
"""
import concurrent.futures as cf
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from macho import MachO  # noqa: E402

BASH = r"C:\Program Files\Git\usr\bin\bash.exe" if os.name == "nt" else "bash"
# search_ofs of each register: sp and r8-r15 sit at 3..11, unusable registers at
# 16..47, and GCC fills the last five places with 0, which is eax again
PLACE = [0, 1, 2, 12, 13, 14, 15, 48, 49, 50, 51, 52]
NAME = "adcbSDp12345"
N = len(PLACE)


def place(ofs):
    return next(i for i, p in enumerate(PLACE + [99]) if ofs <= p) % N if ofs < 53 else 0




def run(mod, rel, force, tag):
    subprocess.run([BASH, "tools/trace.sh", mod, rel, force, tag], capture_output=True, stdin=subprocess.DEVNULL)
    b = "build/%s/%s" % (mod, os.path.splitext(rel)[0])
    return open(b + tag + ".peep2").read().splitlines(), b + ".trace" + tag + ".o"


def main():
    os.chdir(ROOT)
    mod, rel = sys.argv[1:3]
    orig = "orig/PREY_i386" if mod == "engine" else "orig/game_i386.so"
    tr, obj = run(mod, rel, "", "_p")
    # emission order of all functions, from the assembly
    names = []
    for l in open(obj[:-2] + ".s", encoding="latin1"):
        m = re.match(r'"?(_[\w$.]+)"?:', l)
        if m and not m.group(1).endswith(".eh"):
            names.append(m.group(1))
    o = MachO(obj)
    code = {s.name: o.sections[s.sect - 1].sectname for s in o.symbols if s.defined and s.sect
            and o.sections[s.sect - 1].sectname in ("__text", "__textcoal_nt", "__StaticInit")}
    names = [n for n in names if n in code]
    osect = {}
    om = MachO(orig)
    for s in om.symbols:
        if s.defined and s.sect and s.name in code:
            osect[s.name] = om.sections[s.sect - 1].sectname

    def one(k):
        f = ",".join("%s=%d" % (n[1:], PLACE[k]) for n in names)
        t, ob = run(mod, rel, f, "_p%d" % k)
        r = subprocess.run([sys.executable, "tools/compare.py", ob, orig], capture_output=True, text=True).stdout
        ok = set(names) - {l.split()[1] for l in r.splitlines() if l.startswith("DIFF")}
        ex = {}
        for l in t:
            p = l.split()
            if p[0] == "PEEP2":
                ex["_" + p[1]] = 0 if p[2] == "FAIL" else place(int(p[3]))
        return ok, ex

    with cf.ThreadPoolExecutor(12) as x:
        res = list(x.map(one, range(N)))
    st = 0
    print("%-13s %-13s %-4s %s" % ("need", "exit", "ours", "function"))
    for n in names:
        need = "".join(NAME[k] for k in range(N) if n in res[k][0])
        need = "any" if len(need) == N else need or "-"
        ex = [res[k][1].get(n, k) for k in range(N)]
        coal = code[n] == "__textcoal_nt"
        if n not in osect:
            need = "gone"
        elif coal:
            need += "?"
        bad = not coal and need not in ("any", "-", "gone") and NAME[st] not in need
        print("%-13s %-13s %-4s %s%s" % (need, "".join(NAME[e] for e in ex), NAME[st], "coal " if coal else "" , n), "   <<<" if bad else "")
        st = ex[st]


main()
