"""Unattended operand-order search over the engine's differing functions.

GCC orders the operands of commutative operations and comparisons by SSA
version, so the order a source line was written in can flip a `cmp`, `test`
or address operand order. For every function config/PREY/status.txt lists
as DIFF, this swaps the two operands of one binary expression at a time
(==, !=, &, |, +, *) inside the function's body, recompiles the file, and
keeps the change only when the file's matching-function count rises. Each
kept change is committed on its own.

usage: python -I tools/autoswap.py [max_variants_per_function]
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASH = r"C:\Program Files\Git\usr\bin\bash.exe"
ORIG = "orig/PREY_i386"
OPS = r"==|!=|&|\||\+|\*"
ATOM = r"[A-Za-z_][\w\.]*(?:->[\w\.]+)*(?:\[[^\[\]]*\])?(?:\(\s*\))?|\d+(?:\.\d+)?f?"
EXPR = re.compile(r"(?<![\w\.\]>&|=!+*-])(%s)\s+(%s)\s+(%s)(?![\w\.\[(])" % (ATOM, OPS, ATOM))


def run(cmd):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="latin1")


def score(rel):
    run([BASH, "tools/one.sh", "engine", rel])
    o = "build/engine/" + rel.rsplit(".", 1)[0] + ".o"
    t = run(["python", "-I", "tools/compare.py", o, ORIG]).stdout.strip().splitlines()
    m = re.search(r"(\d+) match", t[-1]) if t else None
    return int(m.group(1)) if m else -1


def demangle(names):
    t = run(["llvm-cxxfilt"] + names).stdout.splitlines()
    return dict(zip(names, t))


def main():
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    diffs = [l.split()[3] for l in open(os.path.join(ROOT, "config/PREY/status.txt"))
             if len(l.split()) >= 4 and l.split()[2] == "DIFF"]
    srcs = [l.strip() for l in open(os.path.join(ROOT, "config/PREY/build_list.txt"))]
    objsyms = {}
    for rel in srcs:
        o = os.path.join(ROOT, "build/engine", rel.rsplit(".", 1)[0] + ".o")
        if not os.path.exists(o):
            continue
        for l in run(["llvm-nm", "--defined-only", o]).stdout.splitlines():
            p = l.split()
            if len(p) == 3:
                objsyms.setdefault(p[2], rel)
    dm = demangle(diffs)
    for sym in diffs:
        rel = objsyms.get(sym)
        if not rel or not rel.endswith((".cpp", ".c", ".mm")):
            continue
        name = dm.get(sym, sym)
        qual = name.split("(")[0].split(" ")[-1]
        path = os.path.join(ROOT, "src/game", rel)
        raw = open(path, encoding="latin1", newline="").read()
        crlf = "\r\n" in raw
        text = raw.replace("\r\n", "\n")
        m = re.search(r"^[^\n;{}]*\b%s\s*\([^;{]*\)\s*(const\s*)?\{" % re.escape(qual), text, re.M)
        if not m:
            print("skip (no definition)", qual, flush=True)
            continue
        a = m.end()
        b = text.find("\n}\n", a)
        if b < 0:
            continue
        body = text[a:b]
        base = score(rel)
        print("==", qual, rel, "base", base, flush=True)
        tried, start = 0, 0
        while tried < limit:
            e = None
            for cand in EXPR.finditer(body, start):
                e = cand
                break
            if e is None:
                break
            start = e.start() + 1
            l, op, r = e.group(1), e.group(2), e.group(3)
            if l == r:
                continue
            tried += 1
            nb = body[:e.start()] + "%s %s %s" % (r, op, l) + body[e.end():]
            nt = text[:a] + nb + text[b:]
            open(path, "w", encoding="latin1", newline="").write(nt.replace("\n", "\r\n") if crlf else nt)
            s = score(rel)
            if s > base:
                print("  KEEP %s %s %s -> %d" % (l, op, r, s), flush=True)
                text, body, base = nt, nb, s
                b = a + len(nb)
                start = e.start() + len(e.group(0))
                run(["git", "add", "src/game/" + rel])
                run(["git", "commit", "-qm", "%s: operand order found by autoswap.py (%d match)\n\n"
                     "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" % (qual, s)])
        # leave the file as the best state and its object rebuilt
        open(path, "w", encoding="latin1", newline="").write(text.replace("\n", "\r\n") if crlf else text)
        score(rel)
    print("END", flush=True)


if __name__ == "__main__":
    main()
