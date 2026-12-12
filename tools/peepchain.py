"""Trace the peephole2 scratch-register chain through one translation unit.

GCC's i386 "don't compare memory with zero" peephole2 turns `cmpl $0, MEM`
into `movl MEM, %r; testl %r, %r`, taking %r from peep2_find_free_register,
whose static search_ofs carries over from one function to the next in
emission order. Peephole2 walks each function from its last insn to its
first, so a function's highest-address site is its first pick and its
lowest-address site is its last pick.

For every function in our .s, in emission order (text and coalesced), this
prints the registers of its picks, highest address first, next to the
original's for __text functions. The first function whose first pick
differs while the function emitted before it agreed is where the chain
breaks: the cause is in that previous function (or a coalesced function
between them that the original emits differently).

usage: python -I tools/peepchain.py engine|game <rel.cpp>   (after tools/one.sh)
"""
import os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAT_MOV = re.compile(r'^\s*movl\s+([^,]+),\s*%(\w+)\s*$')
PAT_TEST = re.compile(r'^\s*testl\s+%(\w+),\s*%(\w+)\s*$')


def picks(lines):
    out = []
    for a, b in zip(lines, lines[1:]):
        m = PAT_MOV.match(a); t = PAT_TEST.match(b)
        if m and t and t.group(1) == t.group(2) == m.group(2) and not m.group(1).startswith("%") \
                and not m.group(1).startswith("$"):
            out.append(m.group(2))
    return out[::-1]          # highest address first = processing order


def ours(sfile):
    funcs = []; cur = None; sect = "text"
    for line in open(sfile, encoding="latin1"):
        line = line.rstrip("\n")
        if "__textcoal_nt" in line:
            sect = "coal"
        elif line.startswith("\t.text") or line.startswith("\t.section __TEXT,__text,"):
            sect = "text"
        elif line.startswith("\t.section") or line.startswith("\t.data") or line.startswith("\t.const") \
                or line.startswith("\t.cstring") or line.startswith("\t.literal"):
            sect = "other"
        m = re.match(r'^([_A-Za-z][\w$.]*):$', line)
        if m and sect in ("text", "coal") and not m.group(1).startswith("L") and not m.group(1).endswith(".eh"):
            cur = [m.group(1), sect, []]; funcs.append(cur); continue
        if cur and sect in ("text", "coal") and line.startswith("\t"):
            cur[2].append(line.replace("\t", " "))
    return [(n, s, picks(b)) for n, s, b in funcs]


def orig_picks(binary, name):
    r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "picdis.py"), binary, name],
                       capture_output=True, text=True, cwd=ROOT)
    lines = [" ".join(l.split()[1:]).replace("\t", " ") for l in r.stdout.split("\n") if l.strip()]
    lines = [re.sub(r'\s*(##|;).*$', '', l) for l in lines]
    return picks([" " + l.replace(" ", " ", 1) for l in lines])


def main():
    mod, rel = sys.argv[1], sys.argv[2]
    cfg, binary = ("PREY", "orig/PREY_i386") if mod == "engine" else ("game", "orig/game_i386.so")
    syms = {}
    for l in open(os.path.join(ROOT, "config", cfg, "symbols.txt")):
        p = l.split()
        if len(p) >= 4:
            syms[p[3]] = p[2]
    sfile = os.path.join(ROOT, "build", mod, os.path.splitext(rel)[0] + ".s")
    prev_ok = True
    for n, sect, ps in ours(sfile):
        if not ps:
            continue
        o = orig_picks(binary, n) if syms.get(n) == "__text" else None
        if o is None:
            print("   coal %-60s %s" % (n[:60], " ".join(ps[:6])))
            continue
        ok = o == ps
        flag = "  ok" if ok else (" BREAK" if prev_ok else "  bad")
        print("%s %-60s ours %s | orig %s" % (flag, n[:60], " ".join(ps[:6]), " ".join(o[:6])))
        prev_ok = ok


if __name__ == "__main__":
    main()
