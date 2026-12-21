"""Find the declaration order that gives a function the original's stack slots.

Usage: python -I tools/slotsolve.py engine|game <file under src/game> <mangled symbol> [iterations] [name=offset ...] [seed=N] [-v] [-h] [hoist=a,b]

Compile the file first with the tracing compiler:
    CCBUILD=5363t SV_TRACE=1 tools/one.sh engine renderer/RenderWorld_demo.cpp
The trace is read from build/<module>/<file>.err.  Our code is lined up with the
original's to learn where each variable has to go; tools/slotsim.c replays GCC's
sort and packing over reordered declarations until every variable is there.
Only declarations inside one block are reordered; -h (or hoist=a,b for some) also lets them
move to an enclosing block.  Variables of different blocks
that share a slot are reported with their votes; settle them by hand with
name=offset (offsets as printed, from the top of the frame).
"""
import sys, re, subprocess, collections, difflib, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def dis(path, sym):
    t = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--disassemble-symbols=" + sym, path],
                       capture_output=True, text=True).stdout
    out = []
    for l in t.splitlines():
        m = re.match(r"\s*[0-9a-f]+:\s+(.*?)(\s*##.*)?$", l)
        if m:
            out.append(re.sub(r"\s+", " ", re.sub(r"<.*?>", "", m.group(1))).strip())
    return out

def frame(code):
    """esp and ebp slots as offsets from the top of the local frame"""
    size, reg = 0, "esp"
    for x in code[:40]:
        m = re.match(r"subl \$(0x[0-9a-f]+), %esp", x)
        if m:
            size = int(m.group(1), 16)
            break
    if any(x == "movl %esp, %ebp" for x in code[:6]):
        reg = "ebp"
    return size, reg

SLOT = re.compile(r"(-?0x[0-9a-f]+)?\(%(esp|ebp)([,)])")

def slots(x, reg):
    return [int(m.group(1) or "0", 16) for m in SLOT.finditer(x) if m.group(2) == reg]

def norm(x):
    x = re.sub(r"-?0x[0-9a-f]+(?=\(%e[sb]p)", "S", x)
    x = re.sub(r"%(e?[a-d][xlh]|e?[sd]i|e?[sb]p|xmm\d)", "R", x)
    return re.sub(r"\b0x[0-9a-f]{5,}\b", "A", x) if not x.startswith("j") else x.split()[0]

def trace(err, sym):
    blocks, on, V, C, head = {}, False, {}, {}, None
    for l in open(err, encoding="latin1"):
        f = l.split()
        if not f:
            continue
        if f[0] == "SVB" and not on:
            if f[1] == "1":
                blocks = {}
            blocks[int(f[1])] = int(f[2])
        elif f[0] == "SVF":
            on = "_" + f[4] == sym
            if on:
                head = (int(f[1]), int(f[2]), int(f[3])); V, C = {}, {}; fblocks = dict(blocks)
        elif on and f[0] == "SVC":
            C[int(f[1])] = [int(x) for x in f[2:]]
        elif on and f[0] == "SV":
            i = int(f[1])
            V[i] = dict(size=int(f[2]), align=int(f[3]), block=int(f[4]), art=f[5] == "1", inl=f[6] == "1",
                        off=int(f[7]), name=f[8])
        elif on and f[0] == "SVE":
            return head, V, C, fblocks
    sys.exit("no trace for " + sym)

def targets(ours, orig, V):
    a, ra = frame(ours); b, rb = frame(orig)
    ca, cb = [norm(x) for x in ours], [norm(x) for x in orig]
    # the frame top: find K with slot = offset + K for the variables
    used = collections.Counter(s for x in ours for s in slots(x, ra))
    best = None
    for k in (range(a - 64, a + 65) if ra == "esp" else range(-64, 9)):
        hit = sum(1 for v in V.values() if v["off"] + k in used)
        if best is None or hit > best[0]:
            best = (hit, k)
    K = best[1]; KO = K + (b - a) if ra == "esp" else K
    vote = collections.defaultdict(collections.Counter)
    for t, i1, i2, j1, j2 in difflib.SequenceMatcher(None, ca, cb, autojunk=False).get_opcodes():
        if t != "equal":
            continue
        for x, y in zip(ours[i1:i2], orig[j1:j2]):
            for p, q in zip(slots(x, ra), slots(y, rb)):
                vote[p - K][q - KO] += 1
    return K, a, b, vote

def main():
    mod, rel, sym = sys.argv[1:4]
    rest = [a for a in sys.argv[4:] if a not in ("-v", "-h")]
    want = dict(a.split("=") for a in rest if "=" in a)
    iters = next((int(a) for a in rest if a.isdigit()), 200000)
    base = os.path.join(ROOT, "build", mod, os.path.splitext(rel)[0])
    head, V, C, blocks = trace(base + ".err", sym)
    ours = dis(base + ".o", sym)
    orig = dis(os.path.join(ROOT, "orig", "PREY_i386" if mod == "engine" else "game_i386.so"), sym)
    K, fa, fb, vote = targets(ours, orig, V)
    n = head[0]
    # a slot shared by several variables cannot be told apart by address alone
    T = {}
    for i, v in V.items():
        c = collections.Counter()
        for s, w in vote.items():
            if v["off"] <= s < v["off"] + v["size"]:
                for q, k in w.items():
                    c[q - (s - v["off"])] += k
        shared = [j for j, u in V.items() if j != i and u["off"] < v["off"] + v["size"] and v["off"] < u["off"] + u["size"]]
        if c:
            top, k = c.most_common(1)[0]
            T[i] = top if (not shared or len(c) == 1) else None
            v["votes"] = dict(c)
    for i, v in V.items():		# "name=offset" or "#index=offset" on the command line
        for k in ("#%d" % i, v["name"]):
            if k in want:
                T[i] = None if want[k] == "?" else int(want[k])
    print("frame ours %#x orig %#x  K=%#x  %d variables" % (fa, fb, K, n))
    for i, v in V.items():
        t = T.get(i)
        flag = "" if t is None else ("ok" if t == v["off"] else "MOVE")
        print("%3d block %-4d %-24s size %-5d off %-6d want %-6s %s%s %s" % (i, v["block"], v["name"], v["size"], v["off"],
              t, "tmp " if v["art"] else "", "inl" if v["inl"] else "", flag) + ("  votes %s" % v["votes"] if t is None and v.get("votes") else ""))
    hoistable = want.get("hoist", "").split(",")
    nb = max([v["block"] for v in V.values()] + [max(blocks) if blocks else 0])
    seed = int(want.get("seed", 1))
    lines = ["%d %d %d %d %d %d %d" % (n, head[1], head[2], seed, iters, nb, 1 if "-h" in sys.argv else 0)]
    for i in range(n):
        v = V[i]
        lines.append("%d %d %d %d %d" % (v["size"], v["align"], v["block"], 0 if v["art"] or v["inl"] or not v["block"] else 2 if v["name"] in hoistable else 1,
                     99999 if T.get(i) is None else T[i]))
    for i in range(n):
        lines.append(" ".join(map(str, [len(C[i])] + C[i])))
    lines.append(" ".join(str(blocks.get(b, 0)) for b in range(1, nb + 1)))
    exe = "/opt/slotsim"
    wr = "/mnt/" + ROOT[0].lower() + ROOT[2:].replace("\\", "/")
    env = dict(os.environ, MSYS_NO_PATHCONV="1")
    r = subprocess.run(["wsl", "-d", "prey-decomp", "-u", "root", "--", "bash", "-c",
        "[ %s -nt '%s/tools/slotsim.c' ] || gcc -m32 -O2 -o %s '%s/tools/slotsim.c' -lm; LD_PRELOAD=/opt/bsdqsort.so %s" % (exe, wr, exe, wr, exe)],
        input="\n".join(lines) + "\n", capture_output=True, text=True, env=env)
    out = r.stdout.split("\n")
    if len(out) < 4:
        sys.exit("slotsim failed: " + r.stderr)
    print(r.stderr.strip(), "-> best cost", out[0], "of", sum(t is not None for t in T.values()))
    order = [int(x) for x in out[1].split()]; res = [int(x) for x in out[2].split()]; at = [int(x) for x in out[3].split()]
    for i in range(n):
        if at[i] != V[i]["block"]:
            print("hoist %s#%d from block %d to block %d" % (V[i]["name"], i, V[i]["block"], at[i]))
    if "-v" in sys.argv:
        for i in range(n):
            print("   sim", i, V[i]["name"], res[i])
    by = collections.OrderedDict()
    for i in order:
        by.setdefault(at[i], []).append(i)
    for b, L in by.items():
        now = [i for i in range(n) if V[i]["block"] == b]
        if L != now:
            print("block %d: %s" % (b, ", ".join(V[i]["name"] for i in L)))
    bad = [V[i]["name"] + "#%d" % i for i in range(n) if T.get(i) is not None and res[i] != T[i]]
    if bad:
        print("still wrong:", ", ".join(bad))

main()
