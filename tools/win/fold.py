"""Say which of several identical functions the linker keeps.

link.exe /OPT:ICF keeps one of several identical sections, and which one depends on every section of every object, also on
those it drops because nothing uses them (see "How the linker folds identical functions" in config/win/PLAN.md). What
dropped code the originals had cannot be known. So config/win/fold_client.txt and fold_server.txt list, for every such
place, whose copy the original has: all references to the others are directed to it, and the linker drops the rest.

A line of the list:  <kept module> <symbol> = <module> <symbol> | <module> <symbol> ...
A module is an object of the engine, or library:member.

Where a function stands is given by the source, except for a few functions of templates and pieces of exception handling
that come out in another order than the original's. For them:  move <module> <symbol> after <symbol>
or "after -" for the first of its kind.

The linker takes the members of a library in the order it comes to need them, also for functions it drops later:
    take <library:member> before <library:member>
"""
import collections, os, struct

DIR32, REL32 = 6, 20


class Object:
    def __init__(self, label, data):
        self.label, self.data = label, data
        n, _, self.symp, self.nsym, opt = struct.unpack_from("<HIIIH", data, 2)
        self.strs = self.symp + 18 * self.nsym
        self.symbols, self.sections, self.weak, i = {}, [], {}, 0
        while i < self.nsym:
            raw, val, sec, typ, cls, aux = struct.unpack_from("<8sIhHBB", data, self.symp + 18 * i)
            if raw[:4] == b"\0\0\0\0":
                p = self.strs + struct.unpack("<I", raw[4:])[0]
                raw = data[p:data.index(b"\0", p)]
            self.symbols[i] = (raw.rstrip(b"\0").decode("latin1"), val, sec, cls, aux)
            if cls == 105 and aux:  # a weak name, and what stands in for it
                self.weak[i], = struct.unpack_from("<I", data, self.symp + 18 * (i + 1))
            i += 1 + aux
        for k in range(n):
            h = struct.unpack_from("<8s6I2HI", data, 20 + opt + 40 * k)
            p, count = h[5], h[7]
            if h[9] & 0x01000000:
                count, p = struct.unpack_from("<I", data, p)[0], p + 10
            self.sections.append((h[0].rstrip(b"\0"), h[3], h[4], p, count, h[9]))
        names = collections.defaultdict(list)
        for name, val, sec, cls, aux in self.symbols.values():
            if sec > 0 and not (cls == 3 and aux and val == 0):
                names[sec].append((val, cls != 2, name))
        self.first = {sec: min(v) for sec, v in names.items()}  # section: (offset, static, name) of its first symbol
        self.by_name = {}
        for sec, (_, _, name) in self.first.items():
            self.by_name.setdefault(name, sec)
        self.relocs, self.added, self.addends, self.removed = {}, [], {}, set()

    def add(self, name, value, sec):
        self.added.append((name, value, sec))
        return self.nsym + len(self.added) - 1

    def write(self):
        """The object with its new symbols and changed relocations."""
        d = bytearray(self.data)
        for at, symbol in self.relocs.items():
            struct.pack_into("<I", d, at + 4, symbol)
        for at, value in self.addends.items():
            struct.pack_into("<I", d, at, value & 0xffffffff)
        start = 20 + struct.unpack_from("<H", d, 16)[0]
        for sec in self.removed:
            at = start + 40 * (sec - 1) + 36
            struct.pack_into("<I", d, at, struct.unpack_from("<I", d, at)[0] | 0x800)
            d[at - 36:at - 28] = b".removed"
        if not self.added:
            return bytes(d)
        size, = struct.unpack_from("<I", d, self.strs)
        assert self.strs + size == len(d), self.label
        strings, records = bytearray(d[self.strs:]), bytearray()
        for name, value, sec in self.added:
            records += struct.pack("<IIIhHBB", 0, len(strings), value, sec, 0x20, 2, 0)
            strings += name.encode("latin1") + b"\0"
        struct.pack_into("<I", strings, 0, len(strings))
        struct.pack_into("<I", d, 12, self.nsym + len(self.added))
        return bytes(d[:self.strs] + records + strings)


def move(data, label, moves):
    """The object with sections in another order. moves: [(symbol, symbol it has to follow or "-")]."""
    o = Object(label, data)
    order, missing = list(range(1, len(o.sections) + 1)), []
    for name, before in moves:
        k = o.by_name.get(name)
        b = o.by_name.get(before) if before != "-" else 0
        if k is None or b is None:
            missing.append((label, name if k is None else before))
            continue
        order.remove(k)
        if b:
            order.insert(order.index(b) + 1, k)
        else:
            order.insert(min(order.index(x) for x in order if o.sections[x - 1][0] == o.sections[k - 1][0]), k)
    d, now = bytearray(data), {old: new + 1 for new, old in enumerate(order)}
    start = 20 + struct.unpack_from("<H", data, 16)[0]
    for new, old in enumerate(order):
        d[start + 40 * new:start + 40 * new + 40] = data[start + 40 * (old - 1):start + 40 * old]
    for i, (name, val, sec, cls, aux) in o.symbols.items():
        if sec > 0:
            struct.pack_into("<h", d, o.symp + 18 * i + 12, now[sec])
            if cls == 3 and aux and val == 0:  # a section's own symbol: the section it belongs to
                at = o.symp + 18 * (i + 1) + 12
                owner, kind = struct.unpack_from("<HB", data, at)
                if kind == 5 and owner in now:
                    struct.pack_into("<H", d, at, now[owner])
                    if now[owner] > now[sec]:  # it has to come after what it belongs to, unless it is always linked
                        struct.pack_into("<HB", d, at, 0, 0)
                        flags = start + 40 * (now[sec] - 1) + 36
                        struct.pack_into("<I", d, flags, struct.unpack_from("<I", d, flags)[0] & ~0x1000)
    return bytes(d), missing


def read_takes(path):
    return [(l.split()[1], l.split()[3]) for l in open(path) if l.startswith("take ")]


def read_moves(path):
    found = collections.defaultdict(list)
    for l in open(path):
        if l.startswith("move "):
            _, module, name, _, before = l.split()
            found[module].append((name, before))
    return found


def read_list(path):
    found = []
    for l in open(path):
        if l.strip() and l[0] != "#" and not l.startswith(("move ", "take ")):
            kept, rest = l.rstrip("\n").split(" = ")
            found.append((tuple(kept.split(" ")), [tuple(x.split(" ")) for x in rest.split(" | ")]))
    return found


def steer(modules, entries, wanted=(), common=()):
    """modules: [(label, contents)] in link order. Returns {index: new contents} and what could not be found.

    wanted: names the first object is made to ask for.
    common: variables without a section, which the linker places in the order it first meets them; the first object is
    made to name them in this order."""
    objects = [Object(l, d) for l, d in modules]
    index = {}
    for i, o in enumerate(objects):
        index.setdefault(o.label, i)
    defined = {}
    for i, o in enumerate(objects):
        for name, val, sec, cls, _ in o.symbols.values():
            if cls == 2 and sec > 0:
                defined.setdefault(name, (i, sec, val))
    missing, goes, kept_name = [], {}, {}

    def find(module, name):
        i = index.get(module)
        sec = objects[i].by_name.get(name) if i is not None else None
        if sec is None:
            missing.append((module, name))
            return None
        return i, sec
    for number, (kept, others) in enumerate(entries):
        k = find(*kept)
        if not k:
            continue
        val, static, name = objects[k[0]].first[k[1]]
        if static or defined[name][:2] != k:
            name = "fold$%d" % number
            objects[k[0]].add(name, val, k[1])
        for m in others:
            t = find(*m)
            if t and t != k:
                goes[t] = (name, val, k)
                if objects[t[0]].sections[t[1] - 1][0].endswith(b"$x"):  # these stay with their function, used or not
                    objects[t[0]].removed.add(t[1])
    for i, o in enumerate(objects):
        new = {}
        for name, size, raw, p, count, flags in o.sections:
            if name.startswith(b".debug") or not raw:
                continue
            for j in range(count):
                at = p + 10 * j
                off, s, typ = struct.unpack_from("<IIH", o.data, at)
                if typ not in (DIR32, REL32):
                    continue
                if s in o.weak and o.symbols[s][0] not in defined:
                    s = o.weak[s]
                sym, val, sec, cls, _ = o.symbols[s]
                if sec > 0 and cls != 2:
                    t = (i, sec)
                elif sym in defined:
                    t, val = defined[sym][:2], defined[sym][2]
                else:
                    continue
                if t not in goes:
                    continue
                to, start, k = goes[t]
                if to not in new:
                    here = [n for n, x in enumerate(o.added) if x[0] == to]
                    new[to] = o.nsym + here[0] if here else o.add(to, 0, 0)
                o.relocs[at] = new[to]
                if val != start:
                    where = raw + off - 0
                    o.addends[where] = struct.unpack_from("<I", o.data, where)[0] + val - start
    sizes = {}
    for o in objects:
        for name, val, sec, cls, _ in o.symbols.values():
            if cls == 2 and sec == 0 and val:
                sizes[name] = max(val, sizes.get(name, 0))
    for name in reversed(common):  # the linker places those of one object from the last to the first
        if name in sizes:
            objects[0].add(name, sizes[name], 0)
    for name in wanted:
        if name not in common:
            objects[0].add(name, 0, 0)
    return {i: o.write() for i, o in enumerate(objects) if o.added or o.relocs or o.removed}, missing


def library(path, member, data):
    """Write a library with one object."""
    names = sorted({n for n, val, sec, cls, _ in Object(member, data).symbols.values() if cls == 2 and (sec > 0 or sec == -1 or (sec == 0 and val))})
    text = b"".join(n.encode("latin1") + b"\0" for n in names)
    head = lambda name, size: ("%-16s%-12d%-6s%-6s%-8s%-10d`\n" % (name, 0, "", "", "0", size)).encode()
    pad = lambda b: b + b"\n" * (len(b) & 1)
    size1, size2 = 4 + 4 * len(names) + len(text), 4 + 4 + 4 + 2 * len(names) + len(text)
    at = 8 + 60 + size1 + (size1 & 1) + 60 + size2 + (size2 & 1)
    first = struct.pack(">I", len(names)) + struct.pack(">I", at) * len(names) + text
    second = struct.pack("<III", 1, at, len(names)) + struct.pack("<H", 1) * len(names) + text
    with open(path, "wb") as f:
        f.write(b"!<arch>\n" + head("/", size1) + pad(first) + head("/", size2) + pad(second) + head("member.obj/", len(data)) + pad(data))
