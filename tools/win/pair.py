"""Pair functions that do not match with the unclaimed code of the original.

Usage: python tools/win/pair.py <original> <report of check.py> <objects> [object filter]

Prints per function: address, our size, the original's size, similarity, and what kind of difference it is:
ORDER (same instructions, other order or registers) or CODE. Needs capstone.
"""
import collections, difflib, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check
import capstone
MD = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def ops(code, base):
    """Instructions without addresses: calls, jumps and absolute operands are blanked."""
    out = []
    for i in MD.disasm(code, base):
        o = i.op_str
        if i.mnemonic == "call" or i.mnemonic[0] == "j":
            o = "" if not o.startswith(("e", "dword")) else re.sub(r"0x[0-9a-f]{6,}", "@", o)
        out.append((i.mnemonic, re.sub(r"0x[0-9a-f]{6,}", "@", o)))
    while out and out[-1][0] == "int3":
        out.pop()
    return out


def starts(img, at, size):
    """Function starts in a gap: its beginning and every multiple of 16 after padding."""
    code = img.read(at, size)
    r = [at + len(code) - len(code.lstrip(b"\xcc"))]
    for m in re.finditer(rb"\xcc+", code):
        if (at + m.end()) % 16 == 0 and m.end() < size:
            r.append(at + m.end())
    if at % 16 and code[:1] != b"\xcc":
        r.append(at + 16 - at % 16)
    return sorted(set(r))


def main():
    img = check.Image(sys.argv[1])
    rows = [l.split() for l in open(sys.argv[2])]
    want = sys.argv[4].lower() if len(sys.argv) > 4 else ""
    gaps = [(int(f[1], 16), int(f[2])) for f in rows if f[0] == "OPEN"]
    pieces = []
    for at, size in gaps:
        s = starts(img, at, size) + [at + size]
        for a, b in zip(s, s[1:]):
            code = img.read(a, b - a).rstrip(b"\xcc")
            if len(code) > 8:
                pieces.append((a, len(code), ops(code, a)))
    units = {}
    for u in check.load([sys.argv[3]]):
        units[u.obj, u.name] = u
    matched = collections.defaultdict(list)
    for f in rows:
        if f[0] in ("MATCH", "ADDR"):
            matched[f[3]].append(int(f[1], 16))
    todo = []
    for f in rows:
        if f[0] == "DIFF" and len(f) > 4 and (f[3], f[4]) in units and int(f[2]) > 8 and f[3] in matched:
            u = units[f[3], f[4]]
            todo.append((f[3], f[4], int(f[2]), ops(bytes(u.data).rstrip(b"\xcc"), 0)))
    found = []
    for k, (obj, name, size, mine) in enumerate(todo):
        lo, hi = min(matched[obj]) - 0x8000, max(matched[obj]) + 0x8000
        count = collections.Counter(mine)
        for p, (a, n, theirs) in enumerate(pieces):
            if lo <= a <= hi and 0.6 < (n + 8) / (size + 8) < 1.6:
                q = sum((count & collections.Counter(theirs)).values()) * 2 / (len(mine) + len(theirs))
                if q > 0.5:
                    found.append((q, k, p))
    found.sort(reverse=True)
    kd, pd, out = set(), set(), []
    for q, k, p in found:
        if k in kd or p in pd:
            continue
        kd.add(k), pd.add(p)
        obj, name, size, mine = todo[k]
        a, n, theirs = pieces[p]
        same = collections.Counter(m for m, _ in mine) == collections.Counter(m for m, _ in theirs)
        out.append((a, size, n, q, "ORDER" if same and size == n else "CODE", obj, name))
    out = [o for o in out if want in o[5].lower()]
    for a, size, n, q, kind, obj, name in sorted(out):
        print("%-5s %8x %6d %6d %.3f %-46s %s" % (kind, a, size, n, q, obj, name))
    for kind in ("ORDER", "CODE"):
        print("#", kind, sum(o[4] == kind for o in out), "functions", sum(o[2] for o in out if o[4] == kind), "bytes")
    print("# not paired:", sum(p[1] for i, p in enumerate(pieces) if i not in pd), "bytes")


if __name__ == "__main__":
    main()
