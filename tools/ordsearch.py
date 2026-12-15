"""Greedy search for a source definition order that reproduces the original
function emission order of one translation unit.

Apple GCC 4.0 emits functions in cgraph postorder, which follows definition
order for functions that inline nothing. A wrong emission order changes the
peephole2 scratch registers of later functions, so fixing the order removes
register-only diffs.

usage: python -I tools/ordsearch.py engine|game <rel.cpp> [max_moves]

Each step moves one function definition (with its comment block) to just
after the function that precedes it in the original binary (or before
the one that follows it), compiles, and
keeps the move only if the matching-function count rises, or stays equal
while emission-order inversions drop. The source file is left in its best
state; nothing is committed.
"""
import os, re, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


ENV = dict(os.environ)
ENV["PYTHON"] = sys.executable.replace("\\", "/")
BASH = shutil.which("bash", path=os.environ.get("PATH")) if os.name != "nt" else r"C:\Program Files\Git\usr\bin\bash.exe"


def run(cmd):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="latin1", env=ENV)


def load_syms(cfg):
    sym = {}
    for l in open(os.path.join(ROOT, "config", cfg, "symbols.txt")):
        p = l.split()
        if len(p) >= 4 and p[2] == "__text":
            sym[p[3]] = int(p[0], 16)
    return sym


def emission(sfile, sym):
    sect = "text"; order = []
    for line in open(sfile, encoding="latin1"):
        line = line.rstrip("\n")
        if "__textcoal_nt" in line:
            sect = "coal"
        elif line.startswith("\t.text") or line.startswith("\t.section __TEXT,__text,"):
            sect = "text"
        m = re.match(r'^([_A-Za-z][\w$.]*):$', line)
        if m and sect == "text" and m.group(1) in sym and "tcf" not in m.group(1) \
                and "static_init" not in m.group(1) and "GLOBAL" not in m.group(1):
            order.append(m.group(1))
    return order


def demangle(names):
    out = run(["llvm-cxxfilt"] + [n[1:] if n.startswith("__") else n for n in names]).stdout.split("\n")
    res = {}
    for n, d in zip(names, out):
        d = d.split("(")[0].strip()
        if "::~" in d or re.search(r'(\w+)::\1$', d) or "operator" in d:
            continue
        res[n] = d
    return res


def split_lines(path):
    raw = open(path, encoding="latin1", newline="").read()
    # convert only when every line ends in CRLF; mixed files are edited as is
    crlf = "\r\n" in raw and raw.count("\n") == raw.count("\r\n")
    if crlf:
        raw = raw.replace("\r\n", "\n")
    return raw.split("\n"), crlf


def write_lines(path, L, crlf):
    out = "\n".join(L)
    if crlf:
        out = out.replace("\n", "\r\n")
    open(path, "w", encoding="latin1", newline="").write(out)


def span(L, name):
    pat = re.compile(r'^[A-Za-z].*?(?<![\w:])' + re.escape(name) + r'\s*\(')
    hdr = [i for i, l in enumerate(L) if pat.match(l) and not l.rstrip().endswith(";")]
    if len(hdr) != 1:
        return None
    h = hdr[0]; e = h
    while e < len(L) and L[e] != "}":
        e += 1
    if e >= len(L):
        return None
    b = h
    if b > 0 and L[b - 1].strip() == "*/":
        b -= 1
        while b > 0 and not L[b].startswith("/*"):
            b -= 1
    while b > 0 and L[b - 1].strip() == "":
        b -= 1
    return b, e


def move_after(L, name, anchor):
    s = span(L, name); a = span(L, anchor)
    if not s or not a or s == a:
        return None
    b, e = s
    block = L[b:e + 1]
    M = L[:b] + L[e + 1:]
    a = span(M, anchor)
    if not a:
        return None
    return M[:a[1] + 1] + [""] + [x for x in block if True] + M[a[1] + 1:]


def move_before(L, name, anchor):
    s = span(L, name); a = span(L, anchor)
    if not s or not a or s == a:
        return None
    b, e = s
    block = L[b:e + 1]
    M = L[:b] + L[e + 1:]
    a = span(M, anchor)
    if not a:
        return None
    return M[:a[0]] + block + [""] + M[a[0]:]


_NOTIN = {}


def score(mod, rel, cfg, orig, sym):
    r = run([BASH, "tools/one.sh", mod, rel])
    o = os.path.join(ROOT, "build", mod, os.path.splitext(rel)[0])
    if r.returncode != 0 or not os.path.exists(o + ".o"):
        return None, None
    cmp = run([sys.executable, "tools/compare.py", o + ".o", orig]).stdout.strip().split("\n")[-1]
    m = re.search(r'(\d+) match', cmp)
    # functions the linker dead-stripped are never in the original; only a rise
    # over the file's first count (a renamed static initialiser) is a failure
    ni = re.search(r'(\d+) not in original', cmp)
    ni = int(ni.group(1)) if ni else 0
    base = _NOTIN.setdefault(rel, ni)
    if ni > base:
        return (-1, 0, 0), emission(o + ".s", sym)
    order = emission(o + ".s", sym)
    a = [sym[n] for n in order]
    inv = sum(1 for i in range(len(a) - 1) if a[i] > a[i + 1])
    srt = sorted(a)
    rank = {v: i for i, v in enumerate(srt)}
    disp = sum(abs(i - rank[v]) for i, v in enumerate(a))
    return (int(m.group(1)) if m else -1, -inv, -disp), order


def main():
    mod, rel = sys.argv[1], sys.argv[2]
    limit = int(sys.argv[3]) if len(sys.argv) > 3 else 60
    cfg, orig = ("PREY", "orig/PREY_i386") if mod == "engine" else ("game", "orig/game_i386.so")
    sym = load_syms(cfg)
    path = os.path.join(ROOT, "src", "game", rel)
    best, order = score(mod, rel, cfg, orig, sym)
    if best is None:
        sys.exit("baseline compile failed")
    print("baseline", best, flush=True)
    # whole-file candidate: every definition in original address order
    names = demangle(order)
    srt = [n for n in sorted(order, key=lambda n: sym[n]) if n in names]
    L0, crlf = split_lines(path)
    L = L0
    for a, b in zip(srt, srt[1:]):
        N = move_after(L, names[b], names[a])
        if N is not None:
            L = N
    # keep the first definition first: it names the static initialiser
    def first_def(Lx):
        best = None
        for n in names.values():
            sp = span(Lx, n)
            if sp and (best is None or sp[0] < best[0]):
                best = (sp[0], n)
        return best and best[1]
    f0, f1 = first_def(L0), first_def(L)
    if f0 and f1 and f0 != f1:
        N = move_before(L, f0, f1)
        if N is not None:
            L = N
    if L is not L0:
        write_lines(path, L, crlf)
        sc, o2 = score(mod, rel, cfg, orig, sym)
        if sc is not None and sc > best:
            print("keep full sort", sc, flush=True)
            best, order = sc, o2
        else:
            print("reject full sort", sc, flush=True)
            write_lines(path, L0, crlf)
    tried = set(); moves = 0
    while moves < limit:
        names = demangle(order)
        srt = sorted(order, key=lambda n: sym[n])
        pos = {n: i for i, n in enumerate(srt)}
        cands = []
        for i, n in enumerate(order):
            if pos[n] == 0 or n not in names:
                continue
            prev = srt[pos[n] - 1]
            if prev in names and not (i > 0 and order[i - 1] == prev):
                key = (n, prev, "after")
                if key not in tried:
                    cands.append((abs(i - pos[n]), n, prev, "after"))
            if pos[n] + 1 < len(srt):
                nxt = srt[pos[n] + 1]
                if nxt in names and not (i + 1 < len(order) and order[i + 1] == nxt):
                    key = (n, nxt, "before")
                    if key not in tried:
                        cands.append((abs(i - pos[n]), n, nxt, "before"))
        cands.sort(reverse=True)
        improved = False
        for _, n, prev, how in cands:
            tried.add((n, prev, how))
            L, crlf = split_lines(path)
            N = (move_after if how == "after" else move_before)(L, names[n], names[prev])
            if N is None:
                continue
            write_lines(path, N, crlf)
            sc, o2 = score(mod, rel, cfg, orig, sym)
            if sc is not None and sc > best:
                print("keep", names[n], how, names[prev], sc, flush=True)
                best, order = sc, o2; moves += 1; improved = True
                break
            write_lines(path, L, crlf)
        if not improved:
            break
    score(mod, rel, cfg, orig, sym)
    print("final", best, "moves", moves, flush=True)


if __name__ == "__main__":
    main()
