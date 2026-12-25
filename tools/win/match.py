"""Find the functions of compiled objects in an original Windows binary.

Usage: python tools/win/match.py <original> <object folder or .lib> [...]

A function is found if its bytes occur at a 16-byte boundary of the code section, leaving out the
fields the linker fills in. Where those fields point is not checked yet.
"""
import collections, glob, os, struct, sys


def text_section(path):
    d = open(path, "rb").read()
    pe = struct.unpack_from("<I", d, 60)[0]
    n, o = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    for i in range(n):
        q = pe + 24 + o + 40 * i
        if d[q:q + 6] == b".text\0":
            vs, va, rs, ro = struct.unpack_from("<4I", d, q + 8)
            return d[ro:ro + min(vs, rs)], struct.unpack_from("<I", d, pe + 52)[0] + va


def members(path):
    """The object files of a .lib, or the file itself."""
    d = open(path, "rb").read()
    if d[:8] != b"!<arch>\n":
        yield d
        return
    p = 8
    while p + 60 <= len(d):
        size = int(d[p + 48:p + 58])
        if d[p:p + 1] != b"/" or d[p + 1:p + 2].isdigit():
            m = d[p + 60:p + 60 + size]
            if m[:2] == b"\x4c\x01":
                yield m
        p += 60 + size + (size & 1)


def functions(d):
    """(symbol, code, [relocation offsets]) for each function section of an object file."""
    n, _, symp, nsym, opt = struct.unpack_from("<HIIIH", d, 2)
    strs = symp + 18 * nsym
    secs = [struct.unpack_from("<8s6I2HI", d, 20 + opt + 40 * i) for i in range(n)]
    names, i = {}, 0
    while i < nsym:
        raw, val, sec, typ, cls, aux = struct.unpack_from("<8sIhHBB", d, symp + 18 * i)
        if sec > 0 and typ == 0x20 and cls in (2, 3):
            if raw[:4] == b"\0\0\0\0":
                p = strs + struct.unpack("<I", raw[4:])[0]
                raw = d[p:d.index(b"\0", p)]
            names.setdefault(sec, []).append((val, raw.rstrip(b"\0").decode("latin1")))
        i += 1 + aux
    for k, s in enumerate(secs, 1):
        if s[0].startswith(b".text") and k in names and s[3]:
            code = d[s[4]:s[4] + s[3]]
            rel = [struct.unpack_from("<I", d, s[5] + 10 * j)[0] for j in range(s[7])]
            yield min(names[k])[1], code, rel


def find(text, code, rel):
    fixed = bytearray(b"\1") * len(code)
    for r in rel:
        fixed[r:r + 4] = bytes(4)
    runs, a = [], None
    for i in range(len(code) + 1):
        on = i < len(code) and fixed[i]
        if on and a is None:
            a = i
        if not on and a is not None:
            runs.append((i - a, a))
            a = None
    if not runs:
        return []
    size, at = max(runs)
    key, hits, p = code[at:at + size], [], -1
    while True:
        p = text.find(key, p + 1)
        if p < 0:
            return hits
        s = p - at
        if s >= 0 and s % 16 == 0 and all(text[s + b:s + b + l] == code[b:b + l] for l, b in runs):
            hits.append(s)


def main():
    text, base = text_section(sys.argv[1])
    seen, covered = {}, {}
    for folder in sys.argv[2:]:
        for f in [folder] if os.path.isfile(folder) else sorted(glob.glob(os.path.join(folder, "*.obj"))):
            for d in members(f):
                for name, code, rel in functions(d):
                    if name not in seen:
                        seen[name] = (os.path.basename(f), len(code), find(text, code, rel) if len(code) >= 6 else None)
    ok = {n: v for n, v in seen.items() if v[2]}
    tiny = sum(1 for v in seen.values() if v[2] is None)
    for n, v in ok.items():
        for h in v[2]:
            covered[h] = max(covered.get(h, 0), v[1])
    print("%s: %d functions compiled, %d found, %d not found, %d too small to tell" % (
        os.path.basename(sys.argv[1]), len(seen), len(ok), len(seen) - len(ok) - tiny, tiny))
    print("code covered: %d of %d bytes (%.1f%%)" % (sum(covered.values()), len(text), 100 * sum(covered.values()) / len(text)))
    gaps, end = [], 0
    for h in sorted(covered) + [len(text)]:
        g = text[end:h]
        if len(g.strip(b"\xcc")) >= 16:
            gaps.append((len(g), base + end))
        end = max(end, h + covered.get(h, 0))
    print("not covered: %d bytes in %d places" % (sum(g for g, _ in gaps), len(gaps)))
    with open("build/gaps_%s.txt" % os.environ.get("TAG", "last"), "w") as o:
        for g, a in gaps:
            o.write("%x %d\n" % (a, g))
    with open("build/match_%s.txt" % os.environ.get("TAG", "last"), "w") as o:
        for n, v in sorted(seen.items(), key=lambda x: (x[1][0], x[0])):
            o.write("%s %6d %-40s %s %s\n" % ("TINY " if v[2] is None else "FOUND" if v[2] else "-----", v[1], v[0], n, " ".join(hex(base + h) for h in (v[2] or [])[:3])))


if __name__ == "__main__":
    main()
