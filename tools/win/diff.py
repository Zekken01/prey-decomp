"""Show a compiled function next to the original's code.

Usage: python tools/win/diff.py <original> <object file> <symbol or part of it> <address in hex> [bytes] [-a]

Only lines that differ are shown, with two lines around them; -a shows everything. Addresses are blanked.
Needs llvm-objdump on PATH.
"""
import difflib, os, re, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check


def listing(code, at, names):
    with tempfile.TemporaryDirectory() as d:
        s = os.path.join(d, "c.s")
        open(s, "w").write(".text\n" + "".join(".byte 0x%02x\n" % b for b in code))
        subprocess.run(["clang", "-target", "i686-pc-windows-msvc", "-c", s, "-o", s + ".o"], check=True)
        out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--x86-asm-syntax=intel", s + ".o"], capture_output=True, text=True).stdout
    r = []
    for l in out.splitlines():
        m = re.match(r"\s*([0-9a-f]+):\s*(.*)", l)
        if m:
            p, t = int(m[1], 16), re.sub(r"\s+", " ", m[2]).strip()
            t = re.sub(r" <[^>]*>", "", t)
            r.append((p, t))
    ends = [p for p, _ in r[1:]] + [len(code)]
    res = []
    for (p, t), e in zip(r, ends):
        hit = [names[o] for o in range(p, e) if o in names]
        if re.match(r"(j\w+|loop\w*) 0x", t):
            q = int(t.split()[-1], 16)
            t = "%s %+d" % (t.split()[0], q - p) if not hit else t.split()[0]
        if re.match(r"call 0x", t):
            t = "call"
        if hit:
            t = re.sub(r"0x[0-9a-f]+|\b\d{5,}\b", "@", t)
        res.append((p, t, " ".join(hit)))
    return res


def main():
    args = [a for a in sys.argv[1:] if a != "-a"]
    img = check.Image(args[0])
    u = [u for u in check.load([args[1]]) if u.code and args[2] in u.name][0]
    at = int(args[3], 16)
    size = int(args[4]) if len(args) > 4 else u.size
    ours = listing(u.data, 0, {off: name for off, _, _, name in u.rel})
    raw = img.read(at, size)
    ptr = {i: "" for i in range(size - 3) if any(va <= int.from_bytes(raw[i:i + 4], "little") < va + vs for va, vs, *_ in img.secs)}
    orig = listing(raw, at, ptr)
    norm = lambda t: re.sub(r"@", "0", re.sub(r"0x[0-9a-f]{6,}|\b\d{7,}\b", "0", re.sub(r" [+-]\d+$", "", t)))
    a, b = [norm(t) for _, t, _ in ours], [norm(t) for _, t, _ in orig]
    print(u.obj, u.name, "ours", u.size, "original", size)
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == "equal":
            rows = list(range(i1, i2))
            if "-a" not in sys.argv and len(rows) > 5:
                rows = rows[:2] + [None] + rows[-2:]
            for k in rows:
                print("   ..." if k is None else "   %4x %s  ; %s" % ours[k] if ours[k][2] else "   %4x %s" % ours[k][:2])
        else:
            for k in range(i1, i2):
                print(" - %4x %s%s" % (ours[k][0], ours[k][1], "  ; " + ours[k][2] if ours[k][2] else ""))
            for k in range(j1, j2):
                print(" + %4x %s" % orig[k][:2])


if __name__ == "__main__":
    main()
