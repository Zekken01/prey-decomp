"""Search the definition order of one source file for the original's emission order.

GCC emits functions in call-graph order, which follows from the order they are
defined in and from what gets inlined where. A wrong order changes scratch
registers in every function that comes later, and shifts addresses in the link.

The file is preprocessed once; candidate orders permute its function
definitions in that text, are compiled and assembled in parallel, and scored
in memory (about 15 orders a second), all inside the WSL distro. Comments go
with the definition under them. Definitions inside #if blocks move as a block.

Usage: python -I tools/ordsolve.py engine|game <path under src/game> [seconds] [apply]
Prints each improvement. With "apply" the best order is written to the source.
"""
import multiprocessing as mp
import os
import random
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
WORK = "/tmp/ordsolve"
DEFS = {"engine": "-DMACOS_X -D__DOOM_DLL__ -DID_ENABLE_CURL=1 -DHUMANHEAD -DNDEBUG",
        "game": "-DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG"}
ORIG = {"engine": "orig/PREY_i386", "game": "orig/game_i386.so"}
NOTFUNC = re.compile(r"^(class|struct|typedef|enum|union|extern|namespace|using|template|return|else|public|private|CLASS_|END_|EVENT)\b")


def chunks(lines):
    """[(start, end, movable)] covering every line; end is exclusive."""
    n, i, out, last = len(lines), 0, [], 0
    while i < n:
        l = lines[i]
        end = None
        if re.match(r"\s*#\s*if", l):
            d, j, fn = 0, i, False
            while j < n:
                if re.match(r"\s*#\s*if", lines[j]):
                    d += 1
                elif re.match(r"\s*#\s*endif", lines[j]):
                    d -= 1
                    if not d:
                        break
                if re.match(r"\s*#\s*(include|define|undef|pragma)", lines[j]):
                    fn = None
                if fn is False and re.match(r"^\}", lines[j]) and not lines[j].startswith("};"):
                    fn = True
                j += 1
            if fn:
                end = j + 1
            else:
                i = j + 1
                continue
        elif re.match(r"^[A-Za-z_~]", l) and "(" in "".join(lines[i:i + 2]) and not NOTFUNC.match(l):
            j = i
            while j < min(n, i + 12) and "{" not in lines[j] and ";" not in re.sub(r"//.*", "", lines[j]):
                j += 1
            if j < min(n, i + 12) and "{" in lines[j] and not re.search(r"=\s*\{", "".join(lines[i:j + 1])):
                if lines[j].count("{") == lines[j].count("}"):
                    end = j + 1
                else:
                    k = j + 1
                    while k < n and not lines[k].startswith("}"):
                        k += 1
                    if k < n and not lines[k].startswith("};"):
                        end = k + 1
        if end is None:
            i += 1
            continue
        s = i
        while s > last:
            p = lines[s - 1].strip()
            if p == "" or p.startswith("//"):
                s -= 1
            elif p.endswith("*/"):
                t = s - 1
                while t >= last and "/*" not in lines[t]:
                    t -= 1
                if t < last or not lines[t].strip().startswith("/*"):
                    break
                s = t
            else:
                break
        if s > last:
            out.append((last, s, False))
        out.append((s, end, True))
        last = i = end
    if last < n:
        out.append((last, n, False))
    return out


def setup(mod, rel):
    flags = "tools/flags.txt" if mod == "game" else "tools/flags_engine.txt"
    fd = "config/%s/flags_dirs.txt" % ("game" if mod == "game" else "PREY")
    if os.path.exists(fd):
        for l in open(fd):
            p = l.split()
            if len(p) == 2 and not l.startswith("#") and rel.startswith(p[0]):
                flags = p[1]
    defs = DEFS[mod]
    if rel.startswith("idLib/"):
        defs = defs.replace("-DGAME_DLL ", "")
    return defs.split(), open(flags).read().split()


def dataclass(cls):
    """Stand-in for dataclasses.dataclass, which the distro's Python 3.6 lacks."""
    names = list(cls.__annotations__)

    def init(self, *a, **k):
        for n, v in zip(names, a):
            setattr(self, n, v)
        for n, v in k.items():
            setattr(self, n, v)
    cls.__init__ = init
    return cls


def worker_init(mod):
    global B, compare, asfix
    sys.path.insert(0, HERE)
    try:
        import dataclasses  # noqa: F401
    except ImportError:
        import types
        sys.modules["dataclasses"] = types.ModuleType("dataclasses")
        sys.modules["dataclasses"].dataclass = dataclass
    import asfix
    import compare
    B = compare.MachO(ORIG[mod])
    compare._orig_index(B)


def run(job):
    key, text, flags, ext = job
    b = "%s/w%d" % (WORK, os.getpid())
    open(b + ".ii", "w", encoding="latin1", newline="").write(text)
    r = subprocess.run(["bash", ROOT + "/toolchain/cc.sh", "-b", "5363", b + ".ii", b + ".s", "-fpreprocessed", "-w"] + flags,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, stdin=subprocess.DEVNULL)
    if r.returncode or b"error:" in r.stderr:
        return key, None, r.stderr.decode("latin1")[-300:]
    open(b + ".f.s", "w", encoding="latin1").write(asfix.fix(open(b + ".s", encoding="latin1").read()))
    if subprocess.run(["clang", "--target=i386-apple-darwin8", "-w", "-c", b + ".f.s", "-o", b + ".o"],
                      stdout=subprocess.PIPE, stderr=subprocess.PIPE).returncode:
        return key, None, "assembler"
    _, _, rows = compare.analyse(b + ".o", B)
    diff = sorted(x["sym"] for x in rows if x["status"] == "DIFF")
    miss = sorted(x["sym"] for x in rows if x["status"] == "MISSING")
    seq = [x["addr"] for x in sorted((x for x in rows if x["addr"] and x["sect"].sectname == "__text"),
                                     key=lambda x: x["start"])]
    inv = sum(1 for i in range(len(seq)) for j in range(i + 1, len(seq)) if seq[i] > seq[j])
    return key, (100 * len(miss) + 3 * len(diff) + inv, len(rows) - len(diff) - len(miss), len(diff), inv, diff), ""


def main():
    os.chdir(ROOT)
    mod, rel = sys.argv[1:3]
    limit = next((int(a) for a in sys.argv[3:] if a.isdigit()), 120)
    os.makedirs(WORK, exist_ok=True)
    defs, fl = setup(mod, rel)
    raw = open("src/game/" + rel, encoding="latin1", newline="").read()
    crlf = "\r\n" in raw
    lines = raw.replace("\r\n", "\n").split("\n")
    ch = chunks(lines)
    inc = ["-Igame", "-I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers"]
    subprocess.run(["bash", ROOT + "/toolchain/cc.sh", "-b", "5363", rel, WORK + "/base.ii", "-E"] + defs + inc + fl,
                   cwd="src/game", stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL)
    ext = os.path.splitext(rel)[1]
    # text of each source line after preprocessing; the headers' text goes to
    # the line of the #include that pulled them in
    out, cur, main_ = {}, 0, False
    top = None
    for l in open(WORK + "/base.ii", encoding="latin1"):
        m = re.match(r'# (\d+) "(.*)"', l)
        if m:
            f = m.group(2)
            if top is None:
                top = f
            main_ = f == top
            if main_:
                cur = int(m.group(1)) - 1
            else:
                out.setdefault(cur, []).append(l)
            continue
        out.setdefault(cur, []).append(l)
        if main_:
            cur += 1
    pre = ["".join(x for i in range(s, e) for x in out.get(i, [])) for s, e, _ in ch]
    mov = [i for i, c in enumerate(ch) if c[2]]
    names = [re.sub(r"\s+", " ", next((lines[k] for k in range(ch[i][0], ch[i][1]) if re.match(r"[A-Za-z_~#]", lines[k])), "?"))[:70] for i in range(len(ch))]
    print("%d definitions" % len(mov))
    flags = fl

    def text(order):
        return '# 1 "%s"\n' % rel + "\n".join(pre[i] for i in order)

    worker_init(mod)	# loads the original once; the workers inherit it
    pool = mp.Pool(14)
    base = tuple(range(len(ch)))
    _, sc, err = pool.apply(run, ((base, text(base), flags, ext),))
    if sc is None:
        sys.exit("base does not compile: " + err)
    print("start: match %d differ %d inversions %d" % sc[1:4], flush=True)
    best, bs = base, sc
    cur_, cs = base, sc
    seen = {base}
    t0 = time.time()
    rnd = random.Random(1)
    stale = 0
    tried = 0
    while time.time() - t0 < limit and bs[0] > 0:
        cand = []
        guard = 0
        while len(cand) < 56 and guard < 2000:
            guard += 1
            o = list(cur_)
            for _ in range(rnd.choice([1, 1, 1, 2, 3] if stale < 6 else [1, 2, 3, 5, 8])):
                f = rnd.choice(mov)
                o.remove(f)
                lo = next(k for k, x in enumerate(o) if x in mov) if mov[1:] else 0
                o.insert(rnd.randrange(lo, len(o) + 1), f)
            t = tuple(o)
            if t not in seen:
                seen.add(t)
                cand.append(t)
        if not cand:
            break
        res = [(s, k) for k, s, _ in pool.imap_unordered(run, [(k, text(k), flags, ext) for k in cand]) if s]
        tried += len(cand)
        if not res:
            continue
        s, k = min(res, key=lambda x: (x[0][0], x[1]))
        if s[0] < bs[0]:
            best, bs = k, s
            print("%4ds %5d tried: match %d differ %d inversions %d" % ((time.time() - t0, tried) + s[1:4]), flush=True)
            stale = 0
        else:
            stale += 1
        if s[0] <= cs[0] or stale > 12:
            cur_, cs = (k, s) if s[0] <= cs[0] else (best, bs)
            if stale > 12:
                stale = 0
    pool.terminate()
    print("best after %d orders: match %d differ %d inversions %d" % ((tried,) + bs[1:4]))
    for d in bs[4]:
        print("  still differs:", d[:120])
    if best != base:
        print("order:")
        for i in best:
            if ch[i][2]:
                print("   ", names[i])
        if "apply" in sys.argv:
            t = "\n".join("\n".join(lines[ch[i][0]:ch[i][1]]) for i in best)
            open("src/game/" + rel, "w", encoding="latin1", newline="").write(t.replace("\n", "\r\n") if crlf else t)
            print("written")


if __name__ == "__main__":
    if os.name == "nt":
        w = "/mnt/" + ROOT[0].lower() + ROOT[2:].replace("\\", "/")
        sys.exit(subprocess.run(["wsl", "-d", "prey-decomp", "-u", "root", "--", "python3", "-I", w + "/tools/ordsolve.py"] + sys.argv[1:],
                                stdin=subprocess.DEVNULL, env=dict(os.environ, MSYS_NO_PATHCONV="1")).returncode)
    main()
