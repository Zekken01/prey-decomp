"""Compare a linked file with the original by following references from both at once.

Usage: python tools/win/walk.py <original> <ours> <our .map> [how many lines]

Starts at the exports, the entry point and all pointers in the data sections, and pairs what the two files refer to at
the same place of paired functions. Reports data that differs, code that differs, and functions that are one in one file
and several in the other. Needs capstone ($PYLIB may name a folder that holds it).
"""
import bisect, collections, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.append(os.environ.get("PYLIB", r"F:\fuck around\pylib"))
import capstone
import check


def names(path):
    n = {}
    for l in open(path, encoding="latin1"):
        m = re.match(r"\s*000[1-9]:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8}) (?:f )?(?:i )?\s*(\S+)", l)
        if m:
            n.setdefault(int(m[2], 16), []).append((m[1], m[3]))
    return n


def main():
    a, b, sym = check.Image(sys.argv[1]), check.Image(sys.argv[2]), names(sys.argv[3])
    lines = int(sys.argv[4]) if len(sys.argv) > 4 else 20
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.skipdata = True
    starts = sorted(k for k in sym if a.text_at <= k < b.text_at + len(b.text))
    end = {s: e for s, e in zip(starts, starts[1:] + [b.text_at + len(b.text)])}
    pairs, todo = {}, []
    word = lambda img, at: struct.unpack("<I", img.read(at, 4))[0]
    in_text = lambda img, v: img.text_at <= v < img.text_at + len(img.text)
    votes = collections.defaultdict(collections.Counter)

    def pair(x, y, where):
        if in_text(b, y) != in_text(a, x):
            other.append((x, y, where))
            return
        if in_text(b, y):
            s = starts[bisect.bisect(starts, y) - 1]
            x, y = x - (y - s), s
        votes[y][x] += 1
        if in_text(b, y) and y not in pairs:
            pairs[y] = x
            todo.append((x, y))
    other, data = [], []
    for va, vs, name, raw in b.secs:
        if name not in (".rdata", ".data"):
            continue
        q = [s for s in a.secs if s[2] == name][0]
        if q[0] != va or q[1] != vs:
            print("section", name, "ours", hex(va), hex(vs), "original", hex(q[0]), hex(q[1]))
        n = min(vs, q[1])
        fa, fb = {f for f in a.fixups if va <= f < va + n}, {f for f in b.fixups if va <= f < va + n}
        mask = bytearray(n)
        for f in fa | fb:
            mask[f - va:f - va + 4] = b"\1\1\1\1"
        d = [i for i in range(n) if raw[i] != q[3][i] and not mask[i]]
        data.append((name, len(d), len(fa ^ fb), [hex(va + i) for i in d[:: max(1, len(d) // 12)]][:12]))
        for f in sorted(fa & fb):
            pair(word(a, f), word(b, f), name)
    bad = []
    while todo:
        x, y = todo.pop()
        n = end[y] - y
        p, q = a.read(x, n), b.read(y, n)
        if p is None or q is None:
            bad.append((y, x, n, "outside"))
            continue
        q = q.rstrip(b"\xcc")
        p = p[:len(q)]
        skip = set()
        for i in range(len(q) - 3):
            if y + i in b.fixups and x + i in a.fixups:
                skip.update(range(i, i + 4))
                pair(word(a, x + i), word(b, y + i), "code")
        for ins in md.disasm(bytes(q), y):
            if ins.size >= 5 and (ins.mnemonic == "call" or ins.mnemonic[0] == "j") and ins.op_str.startswith("0x"):
                k = ins.address - y + ins.size - 4
                t = int(ins.op_str, 16)
                if k in skip or y <= t < y + len(q):
                    continue
                skip.update(range(k, k + 4))
                u = x + k + 4 + struct.unpack("<i", p[k:k + 4])[0]
                if in_text(a, u):
                    pair(u, t, "call")
        d = [i for i in range(len(q)) if p[i] != q[i] and i not in skip]
        if d:
            bad.append((y, x, len(q), "%d bytes differ from +%x" % (len(d), d[0])))
    show = lambda y: " = ".join(n for n, _ in sym.get(y, [("?", "")])[:2])[:90] + " " + sym.get(y, [("", "?")])[0][1]
    for d in data:
        print("data %s: %d bytes differ, %d pointers not in both, at %s" % d)
    print("functions paired:", len(pairs), "of", len({s for s in starts}), " with different code:", len(bad))
    for y, x, n, why in sorted(bad, key=lambda r: -r[2])[:lines]:
        print("   ours %x original %x size %d: %s  %s" % (y, x, n, why, show(y)))
    several = [(y, c) for y, c in votes.items() if len(c) > 1]
    print("one in ours, several in the original:", len(several))
    for y, c in sorted(several)[:lines]:
        print("   ours %x original %s  %s" % (y, " ".join("%x*%d" % z for z in c.most_common(4)), show(y)))
    back = collections.defaultdict(set)
    for y, c in votes.items():
        for x in c:
            back[x].add(y)
    several = [(x, s) for x, s in back.items() if len(s) > 1]
    print("one in the original, several in ours:", len(several))
    for x, s in sorted(several)[:lines]:
        print("   original %x ours %s" % (x, "; ".join("%x %s" % (y, show(y)) for y in sorted(s)[:3])))
    unseen = [s for s in starts if s not in pairs]
    print("not reached in ours:", len(unseen), [show(s)[:60] for s in unseen[:lines // 2]])


if __name__ == "__main__":
    main()
