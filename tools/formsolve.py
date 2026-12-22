"""Search equivalent source forms of one function for the original's code.

Applies small meaning-preserving rewrites (those of formgen.py, operand order, compound assignment,
split declarations, if/else order, statement order where nothing depends on
it, a named or removed temporary, nested or joined tests) one after another, keeping what brings the
function closer. Variants are compiled in parallel inside the WSL distro from
a copy of the source on its own disk, and scored by how many instructions
still differ (addresses masked). Combinations are reached because a form that
scores equal may be kept too.

Usage: python -I tools/formsolve.py engine|game <path under src/game> <symbol>
           [seconds] [also=<name>,...] [from=<file>] [control] [apply]
also= lists further functions of the file to rewrite, such as helpers the
function inlines. from= starts from another text of the file, such as a pvar.py
variant (build/_pvar/<n>.cpp). "control" limits the search to tests and guards. With "apply" an improvement is written to the source.
Review an applied form: it must read like something a person wrote.
"""
import difflib
import multiprocessing as mp
import os
import random
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import autoswap  # noqa: E402
import formgen  # noqa: E402
import ordsolve  # noqa: E402

SRC = "/opt/pvsrc"
SIMPLE = re.compile(r"^(\t+)(?!return|break|continue|case|default|if|for|while|do|else|goto|delete)[^{}]*;\s*$")
PURECALL = re.compile(r"^(sizeof|GetBool|GetInteger|GetFloat|GetString|Length|Num|Ptr|fabs|sin|cos|Min|Max|Fabs|Sqrt|ToMat3|idVec[234])$")


def deps(line):
    """(written roots, read identifiers, has an unknown call) of a statement."""
    l = re.sub(r'"[^"]*"', "", re.sub(r"//.*", "", line)).strip()
    calls = [c for c in re.findall(r"(\w+)\s*\(", l) if not PURECALL.match(c)]
    ids = set(re.findall(r"[A-Za-z_]\w*", l))
    m = re.match(r"^(?:(?:const\s+)?[A-Za-z_][\w:<>]*[\s\*&]+)?([A-Za-z_]\w*)[^=!<>+*/&|-]*\s*[-+*/&|]?=(?!=)", l)
    w = {m.group(1)} if m else set()
    if not m:
        d = re.match(r"^(?:const\s+)?[A-Za-z_][\w:<>]*[\s\*&]+(\w+)\s*;", l)
        if d:
            return {d.group(1)}, ids, False
        return ids, ids, True
    lhs = l[:m.end()]
    if "->" in lhs or "[" in lhs or "*" in lhs.split(m.group(1))[0][:1]:
        w |= set(re.findall(r"(?:->|\.)(\w+)", lhs))
    return w, ids, bool(calls)


def independent(a, b):
    wa, ra, ca = deps(a)
    wb, rb, cb = deps(b)
    return not (ca and cb) and not (wa & rb) and not (wb & ra) and not ((ca and wb) or (cb and wa))


def block_end(s, i):
    d = 1
    while i < len(s) and d:
        d += {"{": 1, "}": -1}.get(s[i], 0)
        i += 1
    return i


def scope_end(s, i):
    """Position of the brace that closes the block around i."""
    d = 1
    while i < len(s):
        d += {"{": 1, "}": -1}.get(s[i], 0)
        if not d:
            break
        i += 1
    return i


def cases(body):
    """Moves of one self-contained case to another place in its switch."""
    out = []
    for sw in re.finditer(r"^(\t+)switch ?\(.*\) ?\{\n", body, re.M):
        z = scope_end(body, sw.end())
        at = [m.start() for m in re.finditer(r"^\t*(?:case\b[^\n]*|default):", body[sw.end():z], re.M)]
        ind = min((len(m.group(1)) for m in re.finditer(r"^(\t*)(?:case\b[^\n]*|default):", body[sw.end():z], re.M)), default=0)
        at = [sw.end() + a for a in at if re.match(r"\t{%d}\S" % ind, body[sw.end() + a:])]
        # labels that share a body stay together
        blocks, st = [], None
        for k, a in enumerate(at):
            b = at[k + 1] if k + 1 < len(at) else body.rfind("\n", 0, z) + 1
            st = a if st is None else st
            if re.match(r"\s*(?:case\b[^\n]*|default):\s*$", body[a:b]):
                continue
            blocks.append((st, b))
            st = None
        ends = re.compile(r"(?:break|return[^;{}]*|continue);\s*(?:\}\s*)?(?://[^\n]*\s*)*$")
        ok = [bool(ends.search(body[a:b])) for a, b in blocks]
        for i in range(len(blocks)):
            for j in range(len(blocks)):
                if i == j or j == i + 1 or not ok[i] or (j and not ok[j - 1]) or (i and not ok[i - 1]):
                    continue
                t = body[blocks[i][0]:blocks[i][1]]
                if j < i:
                    out.append((blocks[j][0], blocks[i][1], t + body[blocks[j][0]:blocks[i][0]], "case@%d<%d" % (blocks[i][0], j)))
                elif j > i:
                    out.append((blocks[i][0], blocks[j][0], body[blocks[i][1]:blocks[j][0]] + t, "case@%d>%d" % (blocks[i][0], j)))
            if ok[i] and i < len(blocks) - 1 and all(ok) and (not i or ok[i - 1]):
                t = body[blocks[i][0]:blocks[i][1]]
                out.append((blocks[i][0], blocks[-1][1], body[blocks[i][1]:blocks[-1][1]] + t, "caselast@%d" % blocks[i][0]))
    return out


def negate(c):
    c = c.strip()
    m = re.match(r"^([^&|()]+(?:\([^()]*\))?[^&|()]*?) (==|!=|<=|>=|<|>) ([^&|()]+(?:\([^()]*\))?[^&|()]*)$", c)
    if m and m.group(2) in ("==", "!="):
        return "%s %s %s" % (m.group(1), "!=" if m.group(2) == "==" else "==", m.group(3))
    m2 = re.match(r"^!([\w\.>\[\]-]+(?:\([^()]*\))?)$", c)
    if m2:
        return m2.group(1)
    if re.match(r"^[\w\.>\[\]-]+(?:\([^()]*\))?$", c):
        return "!" + c
    return "!( " + c + " )"


def top_split(c, op):
    """Operands of && or || at the outermost level of a condition."""
    parts, d, st, i = [], 0, 0, 0
    while i < len(c):
        if c[i] in "([":
            d += 1
        elif c[i] in ")]":
            d -= 1
        elif d == 0 and c.startswith(op, i):
            parts.append(c[st:i].strip())
            i += 2
            st = i
            continue
        i += 1
    parts.append(c[st:].strip())
    return parts


JUMP = re.compile(r"^\s*(?:continue|break|return[^;{}]*);\s*\}$")


def control(body):
    """Edits of the control flow: nested against joined tests, split guards,
    guard against nesting, and a named value for a call in a condition."""
    out = []
    ifs = []
    for e in re.finditer(r"^(\t+)if \( (.+) \) \{\n", body, re.M):
        ifs.append((e, block_end(body, e.end())))
    for e, z in ifs:
        ind, c = e.group(1), e.group(2)
        inner = body[e.end():z]
        has_else = re.match(r"\s*else\b", body[z:])
        ands, ors = top_split(c, "&&"), top_split(c, "||")
        if len(ors) == 1 and len(ands) > 1 and not has_else:
            for k in range(1, len(ands)):
                x, y = " && ".join(ands[:k]), " && ".join(ands[k:])
                sub = "\n".join("\t" + l if l else l for l in inner[:-1].rstrip("\t").rstrip("\n").split("\n"))
                out.append((e.start(), z, "%sif ( %s ) {\n%s\tif ( %s ) {\n%s\n%s\t}\n%s}" % (ind, x, ind, y, sub, ind, ind),
                            "nestall@%d:%d" % (e.start(), k)))
        if not has_else and JUMP.match(inner) and len(ors) > 1:
            for k in range(1, len(ors)):
                x, y = " || ".join(ors[:k]), " || ".join(ors[k:])
                out.append((e.start(), z, "%sif ( %s ) {\n%s\n%sif ( %s ) {\n%s" % (ind, x, inner, ind, y, inner),
                            "guards@%d:%d" % (e.start(), k)))
        # if ( A ) { if ( B ) { X } }  ->  if ( A && B ) { X }
        m = re.match(r"\t+if \( (.+) \) \{\n", inner)
        if m and not has_else:
            z2 = block_end(inner, m.end())
            if re.match(r"^\s*\}$", inner[z2:]) and len(ors) == 1 and len(top_split(m.group(1), "||")) == 1:
                sub = "\n".join(l[1:] if l.startswith("\t") else l for l in inner[m.end():z2].split("\n"))
                out.append((e.start(), z, "%sif ( %s && %s ) {\n%s" % (ind, c, m.group(1), sub), "join@%d" % e.start()))
        # two guards in a row with the same way out  ->  one
        m = re.match(r"\n(\t+)if \( (.+) \) \{\n", body[z:])
        if m and m.group(1) == ind and JUMP.match(inner) and not has_else:
            z2 = block_end(body, z + m.end())
            if body[z + m.end():z2] == inner and len(ands) == 1 and len(top_split(m.group(2), "&&")) == 1:
                out.append((e.start(), z2, "%sif ( %s || %s ) {\n%s" % (ind, c, m.group(2), inner), "oneguard@%d" % e.start()))
        # if ( A ) { X } at the end of a loop body  <->  if ( !A ) { continue; } X
        tail = re.match(r"\n(\t*)\}", body[z:])
        if tail and len(tail.group(1)) == len(ind) - 1 and not has_else and not JUMP.match(inner):
            head = body[:e.start()].split("\n")
            for l in reversed(head):
                if l.strip() and len(l) - len(l.lstrip("\t")) < len(ind):
                    if re.match(r"\s*(for|while) \(", l):
                        sub = "\n".join(l2[1:] if l2.startswith("\t") else l2 for l2 in inner.rsplit("\n", 1)[0].split("\n"))
                        out.append((e.start(), z, "%sif ( %s ) {\n%s\tcontinue;\n%s}\n%s" % (ind, negate(c), ind, ind, sub),
                                    "guard@%d" % e.start()))
                    break
        # a call in the condition gets a name first (first operand only: nothing else moves across it)
        first = (ors if len(ors) > 1 else ands)[0]
        m = re.match(r"^(!?)([\w\.>\[\]-]*?(GetBool|GetInteger|GetFloat|Num|Length)\(\))", first)
        if m and not re.search(r"else\s*$", body[:e.start()]):
            t = {"GetBool": "bool", "GetFloat": "float"}.get(m.group(3), "int")
            v = "v%d" % (body.count("\n", 0, e.start()) + 1)
            line = body[e.start():e.end()].replace(m.group(2), v, 1)
            out.append((e.start(), e.end(), "%s%s %s = %s;\n%s" % (ind, t, v, m.group(2), line), "name@%d" % e.start()))
    return out


def generated(body):
    """formgen.py's rewrites as (start, end, replacement, label)"""
    out = []
    b = "{" + body + "}"
    for n, s, e, r, *top in formgen.rewrites(b):
        s, e = max(s - 1, 0), min(e - 1, len(body))
        if top:
            out.append((0, e, "".join(top) + body[:s] + r, n))
        else:
            out.append((s, e, r, n))
    return out


def mutations(body):
    out = control(body) + generated(body) + cases(body)
    for m in autoswap.mutations(body, ["swap", "split", "opeq", "hoist", "nest", "notcmp", "tern"]):
        out.append(m[:4])
    for e in autoswap.EXPR.finditer(body):
        pass
    for e in re.finditer(r"(?<=[(&|] )([\w\.\[\]>-]+(?:\(\))?) (<|>|<=|>=) ([\w\.\[\]>-]+(?:\(\))?)(?= [)&|;])", body):
        f = {"<": ">", ">": "<", "<=": ">=", ">=": "<="}[e.group(2)]
        out.append((e.start(), e.end(), "%s %s %s" % (e.group(3), f, e.group(1)), "flip@%d" % e.start()))
    lines = body.split("\n")
    offs, p = [], 0
    for l in lines:
        offs.append(p)
        p += len(l) + 1
    for k in range(len(lines)):
        m1 = SIMPLE.match(lines[k])
        if not m1:
            continue
        for j in range(k + 1, min(k + 7, len(lines))):
            m2 = SIMPLE.match(lines[j])
            if not m2 or m2.group(1) != m1.group(1) or not independent(lines[k], lines[j]):
                break
            out.append((offs[k], offs[j] + len(lines[j]), "\n".join(lines[k + 1:j + 1] + [lines[k]]), "down@%d,%d" % (k, j)))
        for i in range(k - 1, max(k - 7, -1), -1):
            m2 = SIMPLE.match(lines[i])
            if not m2 or m2.group(1) != m1.group(1) or not independent(lines[i], lines[k]):
                break
            out.append((offs[i], offs[k] + len(lines[k]), "\n".join([lines[k]] + lines[i:k]), "up@%d,%d" % (k, i)))
    # if ( A ) { X } else { Y }  ->  if ( !A ) { Y } else { X }
    for e in re.finditer(r"^(\t+)if \( (.+) \) \{\n", body, re.M):
        a = block_end(body, e.end())
        m2 = re.match(r"\s*else \{\n", body[a:])
        if m2:
            b = block_end(body, a + m2.end())
            out.append((e.start(), b, "%sif ( %s ) {\n%s else {\n%s" % (e.group(1), negate(e.group(2)),
                        body[a + m2.end():b], body[e.end():a]), "ifelse@%d" % e.start()))
    # T x = E;  used once  ->  E in place;  and the reverse for call arguments
    for d in re.finditer(r"^(\t+)(?:const )?([A-Za-z_][\w:]*(?: ?\*| )) ?(\w+) = ([^;{}\n]+);\n", body, re.M):
        uses = [u for u in re.finditer(r"\b%s\b" % d.group(3), body) if not d.start() <= u.start() < d.end()]
        if len(uses) == 1 and uses[0].start() > d.end():
            ex = d.group(4).strip()
            if not re.match(r"^[\w\.>\[\]-]+(\([^()]*\))?$", ex):
                ex = "( " + ex + " )"
            out.append((d.start(), uses[0].end(), body[d.end():uses[0].start()] + ex, "inline@%d:%s" % (d.start(), d.group(3))))
    # T x = E;  used several times  ->  E at every use, a value the compiler names itself;
    # and the reverse: an expression that is written more than once gets a name
    for d in re.finditer(r"^(\t+)(?:const )?([A-Za-z_][\w:]*(?: ?\*| )) ?(\w+) = ([^;{}\n]+);\n", body, re.M):
        z = scope_end(body, d.end())
        rest, v, ex = body[d.end():z], d.group(3), d.group(4).strip()
        if len(re.findall(r"\b%s\b" % v, rest)) < 2 or re.search(r"&%s\b|\b%s\s*([-+*/|&^]|<<|>>)?=(?!=)|(\+\+|--)%s\b|\b%s(\+\+|--)" % (v, v, v, v), rest):
            continue
        if not re.match(r"^[\w\.>\[\]-]+(\([^()]*\))?$", ex):
            ex = "( " + ex + " )"
        out.append((d.start(), z, re.sub(r"(?<![\w.>])%s\b" % v, lambda _: ex, rest), "dup@%d:%s" % (d.start(), v)))
    seen = {}
    for e in re.finditer(r"[A-Za-z_]\w*(?:(?:->|\.)\w+|\[ ?\w+ ?\])+(?:\(\))?", body):
        if not re.match(r"\s*(=(?!=)|[-+*/|&]=|\+\+|--|\()", body[e.end():]):
            seen.setdefault(e.group(0), []).append(e)
    for ex, es in seen.items():
        if len(es) < 2:
            continue
        for i, e in enumerate(es[:-1]):
            st = body.rfind("\n", 0, e.start()) + 1
            m = re.match(r"\t+(?!else|case|\}|for|while)", body[st:])
            if not m or re.search(r"[;{]\s*$", body[:st]) is None:
                continue
            z = scope_end(body, st)
            if es[i + 1].start() < z:
                v = "v%d" % (body.count("\n", 0, st) + 1)
                out.append((st, z, "%s__typeof__( %s ) %s = %s;\n" % (m.group(0), ex, v, ex) + body[st:z].replace(ex, v),
                            "cse@%d:%s" % (st, ex)))
    # plain declarations move to the top of the function
    top = re.match(r"\n*", body).end()
    for d in re.finditer(r"^\t+((?:const )?[A-Za-z_][\w:]*[ \t\*]+\w+(?:\[[^\]]*\])?);\n", body, re.M):
        if not d.group(1).startswith(("return", "delete", "goto")) and d.start() > top:
            out.append((top, d.end(), "\t" + d.group(1) + ";\n" + body[top:d.start()], "top@%d" % d.start()))
    # one declaration of several names, reversed
    for d in re.finditer(r"^(\t+[A-Za-z_][\w:]*\s+)([\w\*]+(?:, ?[\w\*]+)+);$", body, re.M):
        n = re.split(r", ?", d.group(2))
        if len(n) < 7:
            for i in range(len(n)):
                for j in range(i + 1, len(n)):
                    q = n[:]
                    q[i], q[j] = q[j], q[i]
                    out.append((d.start(), d.end(), d.group(1) + ", ".join(q) + ";", "names@%d:%d%d" % (d.start(), i, j)))
    return out


def dis(raw):
    f = "%s/d%d" % (ordsolve.WORK, os.getpid())
    open(f, "wb").write(raw)
    t = subprocess.run(["objdump", "-D", "-b", "binary", "-m", "i386", "--no-show-raw-insn", f],
                       stdout=subprocess.PIPE).stdout.decode()
    out = []
    for l in t.splitlines():
        m = re.match(r"^\s*[0-9a-f]+:\s+(.*)$", l)
        if not m:
            continue
        x = re.sub(r"\s+", " ", m.group(1)).strip()
        if x.startswith(("nop", "xchg %ax,%ax")) or re.match(r"lea 0x0\(%e(\w\w)(,%eiz,1)?\),%e\1$", x):
            continue
        if re.match(r"(j\w+|call) ", x) and "*" not in x:
            x = x.split()[0]
        x = re.sub(r"(?<![\w(-])\$?0x[0-9a-f]{3,}(?!\w*\()", "A", x)
        x = re.sub(r"0x[0-9a-f]{5,}", "A", x)
        out.append(x)
    return out


def nd(a, b):
    n = 0
    for t, i, j, k, l in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if t != "equal":
            n += max(j - i, l - k)
    return n


def link_cases():
    """The sources were written for case-insensitive disks: give every include
    whose spelling differs from the file's a link under that spelling."""
    real, folded = set(), {}
    incs = []
    for dp, ds, fs in os.walk(SRC):
        for n in ds + fs:
            p = os.path.join(dp, n)
            real.add(p)
            if not os.path.islink(p):
                folded.setdefault(p.lower(), p)
        for n in fs:
            if n.endswith((".h", ".cpp", ".c", ".inl", ".mm")) and not n.startswith("zzfs"):
                for i in re.findall(r'^\s*#\s*include\s+"([^"]+)"', open(os.path.join(dp, n), encoding="latin1").read(), re.M):
                    incs.append((dp, i.replace("\\", "/")))
    for dp, i in set(incs):
        for base in (dp, SRC, SRC + "/game", SRC + "/idLib"):
            p = os.path.normpath(os.path.join(base, i))
            if p in real or not p.startswith(SRC):
                continue
            # one path component at a time
            cur = SRC
            for part in p[len(SRC) + 1:].split("/"):
                nxt = cur + "/" + part
                if not os.path.exists(nxt):
                    t = folded.get((os.path.realpath(cur) + "/" + part).lower())
                    if not t:
                        break
                    os.symlink(t, nxt)
                cur = nxt


def run(job):
    key, text = job
    rel, sym, flags, ext, want = CFG
    n = "zzfs%d" % os.getpid()
    f = "%s/%s/%s%s" % (SRC, os.path.dirname(rel), n, ext)
    o = "%s/%s" % (ordsolve.WORK, n)
    open(f, "w", encoding="latin1", newline="").write(text)
    r = subprocess.run(["bash", ROOT + "/toolchain/cc.sh", "-b", "5363", os.path.dirname(rel) + "/" + n + ext, o + ".s", "-w"] + flags,
                       cwd=SRC, stdout=subprocess.PIPE, stderr=subprocess.PIPE, stdin=subprocess.DEVNULL)
    if r.returncode or b"error:" in r.stderr:
        return key, None, r.stderr.decode("latin1")[-400:]
    open(o + ".f.s", "w", encoding="latin1").write(ordsolve.asfix.fix(open(o + ".s", encoding="latin1").read()))
    if subprocess.run(["clang", "--target=i386-apple-darwin8", "-w", "-c", o + ".f.s", "-o", o + ".o"],
                      stdout=subprocess.PIPE, stderr=subprocess.PIPE).returncode:
        return key, None, "assembler"
    m, _, rows = ordsolve.compare.analyse(o + ".o", ordsolve.B)
    diff = sorted(x["sym"] for x in rows if x["status"] == "DIFF")
    miss = sum(1 for x in rows if x["status"] == "MISSING")
    d = 9999
    for x in rows:
        if x["sym"] == sym:
            if x["status"] == "MATCH":
                d = 0
            else:
                raw = m.data[x["sect"].offset + x["start"] - x["sect"].addr:x["sect"].offset + x["end"] - x["sect"].addr]
                d = max(1, nd(want, dis(raw)))
    return key, (d + 5 * len(diff) + 50 * miss, d, len(diff), miss, diff), ""


def main():
    global CFG
    os.chdir(ROOT)
    mod, rel, sym = sys.argv[1:4]
    limit = next((int(a) for a in sys.argv[4:] if a.isdigit()), 180)
    also = next((a[5:].split(",") for a in sys.argv if a.startswith("also=")), [])
    only = "control" in sys.argv
    os.makedirs(ordsolve.WORK, exist_ok=True)
    subprocess.run(["rsync", "-a", "--exclude=zzfs*", "src/game/", SRC + "/"])
    link_cases()
    defs, fl = ordsolve.setup(mod, rel)
    start = next((a[5:] for a in sys.argv if a.startswith("from=")), "src/game/" + rel)
    raw = open(start, encoding="latin1", newline="").read()
    crlf = "\r\n" in raw
    text = raw.replace("\r\n", "\n")
    ordsolve.worker_init(mod)
    B = ordsolve.B
    of = ordsolve.compare._orig_index(B)
    addr = sorted(of[0][sym])[0]
    want = dis(bytes(B.read(addr, of[1][addr].size)))
    CFG = (rel, sym, defs + ["-Igame", "-I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers"] + fl,
           os.path.splitext(rel)[1], want)
    q = subprocess.run(["c++filt", "-_", sym], stdout=subprocess.PIPE).stdout.decode().strip()
    names = [q.split("(")[0].split(" ")[-1]] + also

    def spans(t):
        r = []
        for n in names:
            m = re.search(r"^[^\n;{}]*\b%s\s*\([^;{]*\)\s*(const\s*)?\{" % re.escape(n), t, re.M)
            if m:
                r.append((m.end(), t.index("\n}\n", m.end()) + 1))
        return r

    if not spans(text):
        sys.exit("no definition of " + names[0])
    pool = mp.Pool(int(os.environ.get("PVJOBS") or 14))
    _, sc, err = pool.apply(run, ((0, text),))
    if sc is None:
        sys.exit("base does not compile: " + err)
    print("start: %s differs in %d, file has %d differing" % (names[0], sc[1], sc[2]), flush=True)
    best, bs, bl = text, sc, []
    cur, cs, cl = text, sc, []
    seen = {hash(text)}
    rnd = random.Random(int(os.environ.get("SEED") or 1))
    t0, tried, stale = time.time(), 0, 0

    def step(t):
        a, b = rnd.choice(spans(t))
        ms = (control if only or rnd.random() < 0.3 else mutations)(t[a:b])
        if not ms:
            return None
        s, e, rep, lab = rnd.choice(ms)
        return t[:a] + t[a:b][:s] + rep + t[a:b][e:] + t[b:], lab

    full = True
    while time.time() - t0 < limit and bs[1] > 0:
        cand = []
        if full:  # first every single rewrite of the current text
            for a, b in spans(cur):
                for s, e, rep, lab in (control if only else mutations)(cur[a:b]):
                    t = cur[:a] + cur[a:b][:s] + rep + cur[a:b][e:] + cur[b:]
                    if hash(t) not in seen:
                        seen.add(hash(t))
                        cand.append((t, cl + [lab]))
            full = False
        else:
            for _ in range(400):
                if len(cand) >= 56:
                    break
                t, l = cur, list(cl)
                for _ in range(rnd.choice([1, 2, 2, 3, 4])):
                    r = step(t)
                    if r:
                        t, l = r[0], l + [r[1]]
                if hash(t) not in seen:
                    seen.add(hash(t))
                    cand.append((t, l))
        if not cand:
            break
        res = [(s, k) for k, s, _ in pool.imap_unordered(run, [(i, c[0]) for i, c in enumerate(cand)], 2) if s]
        tried += len(cand)
        if not res:
            continue
        s, k = min(res, key=lambda x: (x[0][0], x[1]))
        if s[0] < bs[0]:
            best, bl = cand[k]
            bs = s
            print("%4ds %5d tried: differs %d, file %d  %s" % (time.time() - t0, tried, s[1], s[2], " ".join(bl)), flush=True)
            stale, full = 0, True
        else:
            stale += 1
        if s[0] <= cs[0]:
            pick = rnd.choice([x for x in res if x[0][0] == s[0]])
            (cur, cl), cs = cand[pick[1]], pick[0]
        elif stale > 10:
            cur, cs, cl, stale = best, bs, bl, 0
    pool.terminate()
    subprocess.run("rm -f %s/%s/zzfs*" % (SRC, os.path.dirname(rel)), shell=True)
    print("best after %d forms: differs %d, file has %d differing" % (tried, bs[1], bs[2]))
    if best != text:
        for l in difflib.unified_diff(text.split("\n"), best.split("\n"), "now", "best", lineterm="", n=1):
            print(l)
        if "apply" in sys.argv:
            open("src/game/" + rel, "w", encoding="latin1", newline="").write(best.replace("\n", "\r\n") if crlf else best)
            print("written")


if __name__ == "__main__":
    if os.name == "nt":
        w = "/mnt/" + ROOT[0].lower() + ROOT[2:].replace("\\", "/")
        sys.exit(subprocess.run(["wsl", "-d", "prey-decomp", "-u", "root", "--", "python3", "-I", w + "/tools/formsolve.py"] + sys.argv[1:],
                                stdin=subprocess.DEVNULL, env=dict(os.environ, MSYS_NO_PATHCONV="1",
                                         WSLENV=os.environ.get("WSLENV", "") + ":PVJOBS:SEED")).returncode)
    main()
