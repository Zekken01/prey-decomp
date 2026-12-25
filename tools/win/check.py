"""Match compiled objects against an original Windows binary, addresses included.

Usage: python tools/win/check.py <original> <report> <object folder or .lib> [...]

Every section of the objects is a unit. A code unit is a candidate for each place of its alignment
whose bytes agree outside the relocated fields. Units with one candidate are placed first. What their
relocated fields point to votes on where functions, tables and data are, and so on until nothing
changes. A code unit is
  MATCH  if it is placed and all it refers to is where the rest of the program says it is,
  ADDR   if the bytes agree but something it refers to is somewhere else, or is another string or number,
  AMBIG  if several places fit and nothing tells which,
  DIFF   if no place fits (also the functions the linker dropped).
"""
import bisect, collections, glob, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from match import members

DIR32, REL32 = 6, 20


class Image:
    def __init__(self, path):
        d = open(path, "rb").read()
        pe = struct.unpack_from("<I", d, 60)[0]
        n, o = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
        self.base = struct.unpack_from("<I", d, pe + 52)[0]
        self.secs = []
        for i in range(n):
            q = pe + 24 + o + 40 * i
            vs, va, rs, ro = struct.unpack_from("<4I", d, q + 8)
            raw = d[ro:ro + min(vs, rs)]
            self.secs.append((self.base + va, vs, d[q:q + 8].rstrip(b"\0").decode("latin1"), raw + bytes(vs - len(raw))))
        rva, rsz = struct.unpack_from("<II", d, pe + 120 + 40)
        self.fixups, i = set(), self.base + rva
        end = i + rsz
        while i < end:
            page, size = struct.unpack("<II", self.read(i, 8))
            if not size:
                break
            for x in struct.unpack("<%dH" % ((size - 8) // 2), self.read(i + 8, size - 8)):
                if x >> 12 == 3:
                    self.fixups.add(self.base + page + (x & 0xfff))
            i += size
        self.imports, at = {}, self.base + struct.unpack_from("<I", d, pe + 128)[0]
        text = lambda a: [raw[a - va:a - va + 200] for va, vs, _, raw in self.secs if va <= a < va + vs][0].split(b"\0")[0].decode("latin1")
        while at != self.base:
            names, _, _, dll, slots = struct.unpack("<5I", self.read(at, 20))
            if not dll:
                break
            for i in range(100000):
                v, = struct.unpack("<I", self.read(self.base + (names or slots) + 4 * i, 4))
                if not v:
                    break
                self.imports[self.base + slots + 4 * i] = (text(self.base + dll), "" if v >> 31 else text(self.base + v + 2))
            at += 20
        self.text_at, _, _, self.text = [s for s in self.secs if s[2] == ".text"][0]

    def read(self, a, n):
        for va, vs, _, raw in self.secs:
            if va <= a and a + n <= va + vs:
                return raw[a - va:a - va + n]
        return None


class Unit:
    __slots__ = ("obj", "name", "group", "code", "bss", "size", "data", "rel", "cand", "at", "status", "why", "align")


def load(paths):
    units, glob_def, order = [], {}, []
    for path in paths:
        if isinstance(path, tuple):  # (name, contents) of an object
            order.append(path)
            continue
        for f in [path] if os.path.isfile(path) else sorted(glob.glob(os.path.join(path, "*.obj"))):
            for k, d in enumerate(members(f)):
                order.append((os.path.basename(f) if not f.endswith(".lib") else "%s#%d" % (os.path.basename(f), k), d))
    for obj, d in order:
        n, _, symp, nsym, opt = struct.unpack_from("<HIIIH", d, 2)
        strs = symp + 18 * nsym
        syms, by_sec, i = {}, collections.defaultdict(list), 0
        while i < nsym:
            raw, val, sec, typ, cls, aux = struct.unpack_from("<8sIhHBB", d, symp + 18 * i)
            if raw[:4] == b"\0\0\0\0":
                p = strs + struct.unpack("<I", raw[4:])[0]
                raw = d[p:d.index(b"\0", p)]
            name = raw.rstrip(b"\0").decode("latin1")
            syms[i] = (name, val, sec, cls)
            if sec > 0 and not (cls == 3 and aux and val == 0):
                by_sec[sec].append((val, cls != 2, name))
            i += 1 + aux
        local = {}
        for k in range(1, n + 1):
            h = struct.unpack_from("<8s6I2HI", d, 20 + opt + 40 * (k - 1))
            sname, size, ptr, prel, nrel, ch = h[0].rstrip(b"\0"), h[3], h[4], h[5], h[7], h[9]
            if ch & 0x200 or ch & 0x800 or sname.startswith(b".debug") or not size:
                continue
            names = sorted(by_sec.get(k, []))
            u = Unit()
            u.group = (obj, sname)
            u.obj, u.code, u.bss, u.size = obj, bool(ch & 0x20), bool(ch & 0x80), size
            u.align = 1 << max((ch >> 20 & 15) - 1, 0)
            u.name = names[0][2] if names else "%s:%d" % (sname.decode("latin1"), k)
            u.data = b"" if u.bss else d[ptr:ptr + size]
            u.rel, u.cand, u.at, u.status, u.why = [], None, None, None, ""
            comdat = bool(ch & 0x1000)
            known = [glob_def[x[2]] for x in names if not x[1] and x[2] in glob_def]
            if known and comdat:
                local[k] = known[0][0]
                continue
            local[k] = u
            units.append(u)
            for val, static, name in names:
                if not static:
                    glob_def.setdefault(name, (u, val))
            p0 = prel
            if ch & 0x01000000:
                nrel, p0 = struct.unpack_from("<I", d, prel)[0], prel + 10
            u.rel = [struct.unpack_from("<IIH", d, p0 + 10 * j) for j in range(nrel)]
        for u in {id(x): x for x in local.values() if x.obj == obj}.values():
            out = []
            for off, si, typ in u.rel:
                if typ not in (DIR32, REL32):
                    continue
                name, val, sec, cls = syms[si]
                if sec > 0 and cls != 2:
                    out.append((off, typ, (local[sec], val) if sec in local else None, name))
                else:
                    out.append((off, typ, name, name))
            u.rel = out
    for u in units:
        u.rel = [(off, typ, glob_def.get(t, t) if isinstance(t, str) else t, name) for off, typ, t, name in u.rel]
    return units


def pieces(u):
    out, a = [], 0
    for off, *_ in sorted(u.rel, key=lambda r: r[0]):
        if off > a:
            out.append((a, off))
        a = off + 4
    if a < u.size:
        out.append((a, u.size))
    return out


def candidates(img, u):
    runs = pieces(u)
    if not runs or max(b - a for a, b in runs) < 3:
        return []
    a, b = max(runs, key=lambda r: r[1] - r[0])
    key, hits, p, text = u.data[a:b], [], -1, img.text
    while True:
        p = text.find(key, p + 1)
        if p < 0:
            return hits
        s = p - a
        if s >= 0 and s % u.align == 0 and all(text[s + x:s + y] == u.data[x:y] for x, y in runs):
            hits.append(img.text_at + s)
            if len(hits) > 4000:
                return hits


def target(img, u, at, off, typ):
    v = img.read(at + off, 4)
    if v is None:
        return None
    v = struct.unpack("<I", v)[0] - struct.unpack_from("<I", u.data, off)[0]
    return (v + (at + off + 4 if typ == REL32 else 0)) & 0xffffffff


def fits(img, u, at, cache):
    k = (id(u), at)
    if k not in cache:
        if u.bss:
            cache[k] = img.read(at, 1) is not None
        else:
            raw = img.read(at, u.size)
            cache[k] = raw is not None and all(raw[x:y] == u.data[x:y] for x, y in pieces(u))
    return cache[k]


def imports(img, u, at):
    """Whether the functions of other programs u calls, were it at this place, have the right names."""
    for off, typ, t, name in u.rel:
        if isinstance(t, str) and t.startswith("__imp__"):
            _, there = img.imports.get(target(img, u, at, off, typ), ("", ""))
            if there and there != t[7:].split("@")[0]:
                return False
    return True


def deep(img, u, at, cache, depth=0):
    """Whether the data u refers to has the right contents too, and what that refers to."""
    k = (id(u), at, "deep")
    if k not in cache:
        cache[k] = True
        for off, typ, t, name in u.rel:
            if t is None or isinstance(t, str) or t[0].code or t[0].bss:
                continue
            a = target(img, u, at, off, typ)
            if a is None or not fits(img, t[0], a - t[1], cache) or depth < 3 and not deep(img, t[0], a - t[1], cache, depth + 1):
                cache[k] = False
                break
    return cache[k]


def key(t):
    """What a reference is about: a name without a definition, a function, or a place in a data section."""
    if isinstance(t, str):
        return t
    return id(t[0]) if t[0].code else (id(t[0]), t[1])


def run(img, units):
    by_id, cache, seen = {id(u): u for u in units}, {}, {}
    for u in units:
        if u.code:
            u.cand = candidates(img, u)
            u.at = u.cand[0] if len(u.cand) == 1 and sum(b - a for a, b in pieces(u)) >= 12 else None

    def refs(u):
        """[(key, address, name)] for the place u is at; a function's address without the offset in its section."""
        k = (id(u), u.at)
        if k not in seen:
            seen[k] = r = []
            for off, typ, t, name in u.rel:
                a = target(img, u, u.at, off, typ) if t is not None else None
                if a is not None:
                    r.append((key(t), a - (t[1] if not isinstance(t, str) and t[0].code else 0), name))
        return seen[k]

    def agrees(u, a, best):
        """Whether the functions u calls, were it at a, are where they are known to be."""
        u.at = a
        return all(best.get(k, by_id[k].at or x) == x for k, x, _ in refs(u) if isinstance(k, int))
    uses = collections.defaultdict(list)
    for loc in img.fixups:
        if img.text_at <= loc < img.text_at + len(img.text):
            uses[struct.unpack("<I", img.read(loc, 4))[0]].append(loc)
    silent, groups = set(), collections.defaultdict(list)
    for u in units:
        if u.code:
            groups[u.group].append(u)
    for turn in range(24):
        votes, secs = collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter)
        for u in units:
            if u.at is not None and id(u) not in silent:
                for k, a, _ in refs(u):
                    votes[k][a] += 1
        best = {k: c.most_common(1)[0][0] for k, c in votes.items()}
        for k, a in best.items():
            if isinstance(k, tuple):
                secs[k[0]][a - k[1]] += votes[k][a]
        changed = 0
        for u in units:
            new = None
            own = votes.get(id(u)) if u.code else secs.get(id(u))
            was, second = u.at, None
            for a, _ in own.most_common(6) if own else ():
                if fits(img, u, a, cache) and imports(img, u, a) and (u.size > 40 or deep(img, u, a, cache)):
                    if agrees(u, a, best):
                        new = a
                        break
                    second = second or a
            if new is None and second and turn > 5 and u.code and 12 <= u.size <= 64 and u.cand and len(u.cand) < 400:
                good = [a for a in u.cand if agrees(u, a, best) and deep(img, u, a, cache)]
                new = good[0] if len(good) == 1 else None
            new = new or second
            u.at = was
            if new is None and u.code and len(u.cand) == 1 and sum(b - a for a, b in pieces(u)) >= 12:
                new = u.cand[0]
            if new is None and u.code and turn > 5 and u.at is not None:
                new = u.at
            if new != u.at:
                u.at, changed = new, changed + 1
        # a unit most of whose references disagree with everyone else is in the wrong place
        silent = set()
        for u in units:
            if u.at is not None:
                r = [(k, a) for k, a, _ in refs(u) if sum(votes[k].values()) > 1]
                if r and sum(best[k] != a for k, a in r) * 2 > len(r):
                    silent.add(id(u))
        if turn >= 5:
            # several places fit: take the one whose references agree, if it is the only one
            def place(k, a):
                if k in best:
                    return best[k]
                return by_id[k].at or a if isinstance(k, int) else a
            taken = {u.at for u in units if u.code and u.at is not None and id(u) not in silent}
            for u in units:
                if u.code and u.at is None and u.cand and u.size >= 12:
                    good = []
                    for c in u.cand:
                        u.at = c
                        if c not in taken and all(place(k, a) == a for k, a, _ in refs(u)) and deep(img, u, c, cache) and imports(img, u, c):
                            good.append(c)
                    u.at = good[0] if len(good) == 1 else None
                    changed += u.at is not None
            # a function that nothing points to can still be found by what it points to itself
            for u in units:
                if u.code and u.at is None and u.rel:
                    best_at = None
                    for off, typ, t, name in u.rel:
                        if typ != DIR32 or t is None:
                            continue
                        a = best.get(key(t))
                        if a is None or len(uses.get(a, ())) > 40:
                            continue
                        a += 0 if isinstance(t, str) or not t[0].code else t[1]
                        for loc in uses.get(a + struct.unpack_from("<I", u.data, off)[0], ()):
                            at = loc - off
                            if at in taken or at % u.align or not fits(img, u, at, cache):
                                continue
                            u.at = at
                            if all(best.get(k, x) == x for k, x, _ in refs(u)):
                                best_at = at
                                break
                        if best_at:
                            break
                    u.at = best_at
                    if best_at:
                        taken.add(best_at)
                        changed += 1
            # the linker keeps the functions of an object in order, each at the next multiple of 16
            for run_ in groups.values():
                for step in (1, -1):
                    last = None
                    for u in run_[::step]:
                        if u.at is not None and id(u) not in silent:
                            last = u
                        elif u.at is None and last is not None and sum(y - x for x, y in pieces(u)) >= 5:
                            a = (last.at + last.size + u.align - 1 & -u.align) if step == 1 else (last.at - u.size & -u.align)
                            if a not in taken and fits(img, u, a, cache):
                                u.at, last = a, u
                                taken.add(a)
                                changed += 1
        if not changed and turn > 8:
            break
    def literal(k, a):
        """A string or a number that is not the one the original has there."""
        t = by_id[k[0]] if isinstance(k, tuple) else None
        return t is not None and t.name.startswith(("??_C@", "__real@")) and img.read(a - k[1], t.size) != t.data
    for u in units:
        if u.at is None:
            u.status = ("AMBIG" if u.cand else "DIFF") if u.code else "-"
            continue
        bad = {name for k, a, name in refs(u) if best.get(k, a) != a or (isinstance(k, int) and by_id[k].at != a)
               or literal(k, a)}
        u.status, u.why = ("ADDR", " ".join(sorted(bad)[:4])) if bad else ("MATCH", "")


def main():
    img, units = Image(sys.argv[1]), load(sys.argv[3:])
    run(img, units)
    code = [u for u in units if u.code]
    cover = {}
    for u in code:
        if u.at is not None:
            for good in [u.status == "MATCH"]:
                old = cover.get(u.at, (0, False))
                cover[u.at] = (max(old[0], u.size), old[1] or good)
    c = collections.Counter(u.status for u in code)
    print("%s: code sections %s" % (os.path.basename(sys.argv[1]), dict(c)))
    gaps, end, pad = [], img.text_at, 0
    for at in sorted(cover) + [img.text_at + len(img.text)]:
        g = img.read(end, at - end) if at > end else b""
        if len(g.strip(b"\xcc")) >= 5:
            gaps.append((end, len(g)))
        else:
            pad += len(g)
        end = max(end, at + cover.get(at, (0,))[0])
    total = len(img.text) - pad
    good = sum(n for n, g in cover.values() if g)
    print("matched, addresses included: %d places, %d of %d bytes without padding (%.2f%%)" % (sum(g for _, g in cover.values()), good, total, 100 * good / total))
    print("bytes agree, an address does not: %d places, %d bytes" % (sum(not g for _, g in cover.values()), sum(n for n, g in cover.values() if not g)))
    print("open: %d places, %d bytes" % (len(gaps), sum(n for _, n in gaps)))
    with open(sys.argv[2], "w") as o:
        for u in sorted(code, key=lambda u: (u.at is None, u.at or 0, u.obj)):
            o.write("%s %8s %6d %-46s %s%s\n" % (u.status, "%x" % u.at if u.at else "-", u.size, u.obj, u.name, " | " + u.why if u.why else ""))
        for a, n in gaps:
            o.write("OPEN  %8x %6d\n" % (a, n))


if __name__ == "__main__":
    main()
