"""Unattended operand-order search over the engine's differing functions.

GCC orders the operands of commutative operations and comparisons by SSA
version, so the order a source line was written in can flip a `cmp`, `test`
or address operand order. For every function config/PREY/status.txt lists
as DIFF, this swaps the two operands of one binary expression at a time
(==, !=, &, |, +, *) inside the function's body, recompiles the file, and
keeps the change only when the file's matching-function count rises and the
edited function itself matches. Each kept change is committed on its own.

usage: python -I tools/autoswap.py [max_variants_per_function]
(AUTOSWAP_FROM=<name> resumes at a function; AUTOSWAP_FILE=<part of path> limits to files)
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


DECL = re.compile(r"^(\t+)((?:const\s+)?[A-Za-z_][\w:<>\s\*&]*?[\w>\*&])\s+(\w+)\s*(?:=\s*([^;]+)|\(([^;]*)\))\s*;$", re.M)


def matches(rel, name):
    """True when the edited function itself matches the original."""
    obj = "build/engine/" + os.path.splitext(rel)[0] + ".o"
    out = subprocess.run([sys.executable, "tools/compare.py", obj, ORIG], cwd=ROOT, stdout=subprocess.PIPE).stdout
    syms = [l.split()[1] for l in out.decode("latin1").splitlines() if l.startswith("DIFF")]
    args = re.findall(r"[A-Za-z_]\w*", name.split("(")[0])[-1]
    return not any(args in x for x in syms)


def mutations(body, modes):
    """(start, end, replacement, label) for one-site rewrites of body."""
    out = []
    if "swap" in modes:
        for e in EXPR.finditer(body):
            l, op, r = e.groups()
            if l != r:
                out.append((e.start(), e.end(), "%s %s %s" % (r, op, l), "swap@%d:%s" % (e.start(), e.group(0))))
    if "cast" in modes:
        for e in EXPR.finditer(body):
            l, op, r = e.groups()
            if op in ("&", "|", "==", "!="):
                out.append((e.start(), e.end(), "(unsigned)%s %s %s" % (l, op, r), "castl@%d:%s" % (e.start(), e.group(0))))
                out.append((e.start(), e.end(), "%s %s (unsigned)%s" % (l, op, r), "castr@%d:%s" % (e.start(), e.group(0))))
    if "split" in modes:
        for d in DECL.finditer(body):
            ind, typ, name, init, args = d.groups()
            if typ.strip() in ("return", "else", "delete", "goto") or typ.startswith("const"):
                continue
            rhs = init if init is not None else "%s( %s )" % (typ.strip(), args.strip()) if args.strip() else None
            if rhs is None:
                continue
            out.append((d.start(), d.end(), "%s%s %s;\n%s%s = %s;" % (ind, typ, name, ind, name, rhs.strip()),
                        "split@%d:%s" % (d.start(), name)))
    if "lineswap" in modes:
        # two adjacent simple statements at the same indentation
        lines = body.split("\n")
        pos = 0
        offs = []
        for l in lines:
            offs.append(pos)
            pos += len(l) + 1
        simple = re.compile(r"^(\t+)(?!return|break|continue|case|default|if|for|while|do|else|goto)[^{}]*;\s*$")
        for k in range(len(lines) - 1):
            m1, m2 = simple.match(lines[k]), simple.match(lines[k + 1])
            if m1 and m2 and m1.group(1) == m2.group(1) and lines[k] != lines[k + 1]:
                st, en = offs[k], offs[k + 1] + len(lines[k + 1])
                out.append((st, en, lines[k + 1] + "\n" + lines[k], "lineswap@%d:%s" % (k, lines[k].strip()[:30])))
    if "opeq" in modes:
        for e in re.finditer(r"\b([\w\.\[\]>-]+)\s*=\s*\1\s*([+\-*/|&])\s*([^;]+);", body):
            out.append((e.start(), e.end(), "%s %s= %s;" % (e.group(1), e.group(2), e.group(3)), "opeq@%d" % e.start()))
        for e in re.finditer(r"\b([\w\.\[\]>-]+)\s*([+\-*/|&])=\s*([^;]+);", body):
            out.append((e.start(), e.end(), "%s = %s %s %s;" % (e.group(1), e.group(1), e.group(2), e.group(3)), "unopeq@%d" % e.start()))
    if "hoist" in modes:
        m0 = re.match(r"\n?(\t)", body)
        for e in re.finditer(r"for \( int (\w+) = ", body):
            v = e.group(1)
            nb = body[:e.start()] + "for ( %s = " % v + body[e.start() + len(e.group(0)):]
            out.append((0, len(body), "\n\tint %s;" % v + nb if not nb.startswith("\n") else "\n\tint %s;" % v + nb,
                        "hoist@%d:%s" % (e.start(), v)))
    if "nest" in modes:
        # if ( A && B ) {  ->  if ( A ) if ( B ) {   (only when no else follows)
        for e in re.finditer(r"\bif \( ([^()&|]+(?:\([^()]*\))?[^()&|]*) && ([^()&|]+(?:\([^()]*\))?[^()&|]*) \) \{", body):
            depth, k = 1, e.end()
            while k < len(body) and depth:
                depth += {"{": 1, "}": -1}.get(body[k], 0)
                k += 1
            if re.match(r"\s*else\b", body[k:]):
                continue
            out.append((e.start(), e.end(), "if ( %s ) if ( %s ) {" % (e.group(1).strip(), e.group(2).strip()),
                        "nest@%d" % e.start()))
    if "notcmp" in modes:
        for e in re.finditer(r"\( !([A-Za-z_][\w\.\[\]>-]*(?:\(\s*\))?) \)", body):
            out.append((e.start(), e.end(), "( %s == 0 )" % e.group(1), "not0@%d" % e.start()))
        for e in re.finditer(r"\( ([A-Za-z_][\w\.\[\]>-]*(?:\(\s*\))?) == (?:0|NULL) \)", body):
            out.append((e.start(), e.end(), "( !%s )" % e.group(1), "eq0@%d" % e.start()))
        for e in re.finditer(r"\( ([A-Za-z_][\w\.\[\]>-]*(?:\(\s*\))?) != (?:0|NULL) \)", body):
            out.append((e.start(), e.end(), "( %s )" % e.group(1), "ne0@%d" % e.start()))
    if "tern" in modes:
        for e in re.finditer(r"^(\t+)([A-Za-z_][\w\.\[\]>-]*) = ([^;?\n]+?) \? ([^;:\n]+?) : ([^;\n]+);$", body, re.M):
            ind, x, c, p1, p2 = e.groups()
            out.append((e.start(), e.end(), "%sif ( %s ) {\n%s\t%s = %s;\n%s} else {\n%s\t%s = %s;\n%s}"
                        % (ind, c.strip(" ()") if c.strip().startswith("(") and c.strip().endswith(")") else c.strip(),
                           ind, x, p1.strip(), ind, ind, x, p2.strip(), ind), "tern@%d" % e.start()))
        for e in re.finditer(r"^(\t+)if \( (.+) \) \{\n\1\t([A-Za-z_][\w\.\[\]>-]*) = ([^;\n]+);\n\1\} else \{\n\1\t\3 = ([^;\n]+);\n\1\}", body, re.M):
            ind, c, x, p1, p2 = e.groups()
            out.append((e.start(), e.end(), "%s%s = ( %s ) ? %s : %s;" % (ind, x, c, p1, p2), "untern@%d" % e.start()))
    if "linemove" in modes:
        lines = body.split("\n")
        pos, offs = 0, []
        for l in lines:
            offs.append(pos)
            pos += len(l) + 1
        simple = re.compile(r"^(\t+)(?!return|break|continue|case|default|if|for|while|do|else|goto)[^{}]*;\s*$")
        for k in range(len(lines)):
            m1 = simple.match(lines[k])
            if not m1:
                continue
            for d in (2, 3, 4):
                j = k + d
                if j >= len(lines) or not all(simple.match(lines[t]) and simple.match(lines[t]).group(1) == m1.group(1)
                                              for t in range(k + 1, j + 1)):
                    break
                seg = lines[k + 1:j + 1] + [lines[k]]
                out.append((offs[k], offs[j] + len(lines[j]), "\n".join(seg), "down%d@%d" % (d, k)))
                seg = [lines[j]] + lines[k:j]
                out.append((offs[k], offs[j] + len(lines[j]), "\n".join(seg), "up%d@%d" % (d, j)))
    return out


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
    modes = sys.argv[2].split(",") if len(sys.argv) > 2 else ["swap"]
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
    start = os.environ.get("AUTOSWAP_FROM")
    for sym in diffs:
        if start:
            if start not in dm.get(sym, sym):
                continue
            start = None
        rel = objsyms.get(sym)
        if not rel or not rel.endswith((".cpp", ".c", ".mm")):
            continue
        if os.environ.get("AUTOSWAP_FILE") and os.environ["AUTOSWAP_FILE"] not in rel:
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
        tried, seen = 0, set()
        while tried < limit:
            cands = [c for c in mutations(body, modes) if c[3] not in seen]
            if not cands:
                break
            ms, me, rep, label = cands[0]
            seen.add(label)
            tried += 1
            nb = body[:ms] + rep + body[me:]
            nt = text[:a] + nb + text[b:]
            open(path, "w", encoding="latin1", newline="").write(nt.replace("\n", "\r\n") if crlf else nt)
            s = score(rel)
            # A line swap or move can change what the function does. Only an exact
            # match of the edited function itself proves that it did not.
            if s > base and matches(rel, name):
                print("  KEEP %s -> %d" % (label, s), flush=True)
                text, body, base = nt, nb, s
                b = a + len(nb)
                run(["git", "add", "src/game/" + rel])
                run(["git", "commit", "-qm", "%s: source form found by autoswap.py (%d match)\n\n"
                     "Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>" % (qual, s)])
        # leave the file as the best state and its object rebuilt
        open(path, "w", encoding="latin1", newline="").write(text.replace("\n", "\r\n") if crlf else text)
        score(rel)
    print("END", flush=True)


if __name__ == "__main__":
    main()
