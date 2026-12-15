"""Relink matched functions into a copy of the original binary.

Usage:
    python tools/relink.py <build dir> <original binary> <output binary> [-v] [obj ...]

compare.py masks every byte a relocation patches, so a MATCH there says
nothing about where calls, globals, strings and stubs point. This tool is the
missing half: it acts as a placement linker. For every function compare.py
calls MATCH it takes our object's bytes, resolves each relocation against the
original binary's addresses, and writes the result at the function's original
address. Every other byte (functions that still differ, data, third-party code
not built here, headers) is copied from the original.

How an object address is found in the original:
  - code: the function holding it, paired as compare.py pairs it;
  - __cstring, __literal4, __literal8: by content;
  - stubs and non-lazy pointers: by the symbol behind the entry;
  - other data: by the nearest symbol at or before it, by name;
  - unnamed tables (switch jump tables): relocated, then found by content.

A relinked function equal to the original proves its relocations point at the
same targets. Reports per-function mismatches and writes the output binary;
when nothing mismatches the output is byte-identical to the original.
"""
import bisect
import glob
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare  # noqa: E402
from macho import MachO, relocations  # noqa: E402

LIT = {"__literal4": 4, "__literal8": 8}
ENTRY = {"__cfstring": 16, "__message_refs": 4, "__cls_refs": 4, "__sel_fixup": 4}
STUBS = ("__jump_table", "__pointers", "__nl_symbol_ptr", "__la_symbol_ptr", "__picsymbol_stub",
         "__symbol_stub", "__picsymbolstub1")


class Orig:
    """Lookups on the original binary, built once."""

    def __init__(self, b):
        self.b = b
        self.cands, self.funcs, _ = compare._orig_index(b)
        self.cstr = {}
        self.cstr_all = {}
        self.lit = {}
        self.ind = {}
        self.sect_by_name = {}
        for s in b.sections:
            self.sect_by_name.setdefault((s.segname, s.sectname), s)
            if s.sectname == "__cstring":
                raw = b.data[s.offset:s.offset + s.size]
                p = 0
                while p < len(raw):
                    e = raw.find(b"\0", p)
                    if e < 0:
                        break
                    self.cstr.setdefault(raw[p:e], s.addr + p)
                    self.cstr_all.setdefault(raw[p:e], set()).add(s.addr + p)
                    p = e + 1
            elif s.sectname in LIT:
                k = LIT[s.sectname]
                raw = b.data[s.offset:s.offset + s.size]
                for p in range(0, s.size - k + 1, k):
                    self.lit.setdefault((k, raw[p:p + k]), s.addr + p)
            elif s.sectname in STUBS:
                size = s.reserved2 if s.reserved2 else 4
                for a in range(s.addr, s.end, size):
                    nm = b.indirect_name(s, a)
                    if nm is not None:
                        self.ind.setdefault((s.sectname, nm), a)

    def unique(self, name):
        c = self.cands.get(name)
        if c and len(c) == 1:
            return next(iter(c))
        return None


def sect_of(o, a):
    for s in o.sections:
        if s.addr <= a < s.end:
            return s
    for s in o.sections:
        if s.size == 0 and a == s.addr:
            return s
    return None


class Linker:
    def __init__(self, orig_path):
        self.b = MachO(orig_path)
        self.orig = Orig(self.b)
        self.dup = {}     # (sectname, name, obj) -> original address
        self.content_hits = 0   # references settled by identical content, not by address

    def pair_duplicates(self, objs):
        """File-static data with a name many files share (METERS_TO_DOOM,
        ios_base::Init objects): the linker lays data out in the same file
        order as code, so the k-th file by code address owns the k-th copy
        by data address. Pairs only when the counts agree."""
        cands = self.orig.cands
        groups = {}
        for obj in objs:
            o = MachO(obj)
            anchor = None
            for sy in o.symbols:
                if sy.defined and sy.external:
                    sec = o.sections[sy.sect - 1]
                    if sec.sectname == "__text":
                        a = self.orig.unique(sy.name)
                        if a is not None and (anchor is None or a < anchor):
                            anchor = a
            if anchor is None:
                continue
            for sy in o.symbols:
                if not sy.defined or sy.name.startswith("L"):
                    continue
                sec = o.sections[sy.sect - 1]
                if sec.sectname in compare.CODE:
                    continue
                c = cands.get(sy.name)
                if c and len(c) > 1:
                    groups.setdefault((sec.sectname, sy.name), []).append((anchor, obj))
        for (sect, name), lst in groups.items():
            addrs = sorted(a for a in cands[name]
                           if any(s_.sectname == sect and s_.addr <= a < s_.end for s_ in self.b.sections))
            if len(addrs) != len(lst):
                continue
            for (_, obj), a in zip(sorted(lst), addrs):
                self.dup[(sect, name, obj)] = a

    def load(self, obj):
        o, locate, rows = compare.analyse(obj, self.b)
        self.o, self.locate, self.rows = o, locate, rows
        self.funcs = compare.object_functions(o)
        self.fstarts = {}
        for name, sect, start, end in self.funcs:
            self.fstarts.setdefault(sect.index, []).append((start, end, name, sect))
        for v in self.fstarts.values():
            v.sort()
        self.syms = {}
        for s in o.symbols:
            if s.defined and not s.name.endswith(".eh"):
                self.syms.setdefault(s.sect, []).append((s.value, s.name))
        for v in self.syms.values():
            v.sort()
        self.relocs = {s.index: relocations(o, s) for s in o.sections}
        self.stubs = self.read_stubs(obj)
        self.located = {}
        for r in rows:
            if r["addr"] is not None:
                self.located[(r["sect"].index, r["start"])] = r["addr"]
        return rows

    @staticmethod
    def read_stubs(obj):
        """Entry order of each stub and pointer section, from the assembly
        next to the object. The assembler's indirect symbol table does not
        keep each section's entries together, so its reserved1 index cannot
        be trusted; the source order can."""
        # check.py writes .fixed.s only when the fix-up changes the text, so
        # an older one may be left behind: use it only if it is current
        fx, sp = obj[:-2] + ".fixed.s", obj[:-2] + ".s"
        if os.path.exists(fx) and (not os.path.exists(sp) or os.path.getmtime(fx) >= os.path.getmtime(sp)):
            sp = fx
        if not os.path.exists(sp):
            return None
        out = {}
        cur = None
        for line in open(sp, encoding="latin1"):
            t = line.strip()
            if t.startswith(".section"):
                parts = t[len(".section"):].split(",")
                cur = parts[1].strip() if len(parts) > 1 else None
            elif t in (".text", ".data", ".const", ".cstring"):
                cur = None
            elif t.startswith(".non_lazy_symbol_pointer"):
                cur = "__nl_symbol_ptr"
            elif t.startswith(".indirect_symbol") and cur:
                out.setdefault(cur, []).append(t.split()[1])
        return out

    def stub_name(self, s, ea):
        size = s.reserved2 if s.reserved2 else 4
        k = (ea - s.addr) // size
        if self.stubs is not None and s.sectname in self.stubs:
            lst = self.stubs[s.sectname]
            return lst[k] if k < len(lst) else None
        return self.o.indirect_name(s, ea)

    # ---- object address -> original address --------------------------------
    def map(self, a):
        o = self.o
        s = sect_of(o, a)
        if s is None:
            return None
        if s.sectname in compare.CODE:
            fl = self.fstarts.get(s.index, [])
            i = bisect.bisect_right(fl, (a, float("inf"))) - 1
            if i < 0:
                return None
            start, end, name, sect = fl[i]
            if not start <= a <= end:
                return None
            base = self.located.get((s.index, start))
            if base is None:
                base = self.locate(name, sect, start)
            return None if base is None else base + (a - start)
        if s.sectname == "__cstring":
            raw = o.data[s.offset:s.offset + s.size]
            off = a - s.addr
            st = raw.rfind(b"\0", 0, off) + 1
            e = raw.find(b"\0", st)
            t = self.orig.cstr.get(raw[st:e])
            if t is None:
                return None
            allc = self.orig.cstr_all[raw[st:e]]
            h = getattr(self, "hint", None)
            if len(allc) > 1 and h is not None and (h - (off - st)) in allc:
                # the same string kept more than once: the original's copy
                # holds the same bytes
                self.content_hits += 1
                return h
            return t + (off - st)
        if s.sectname in LIT:
            k = LIT[s.sectname]
            off = a - s.addr
            p = off - off % k
            t = self.orig.lit.get((k, o.data[s.offset + p:s.offset + p + k]))
            return None if t is None else t + (off - p)
        if s.sectname in STUBS:
            size = s.reserved2 if s.reserved2 else 4
            ea = s.addr + (a - s.addr) // size * size
            nm = self.stub_name(s, ea)
            if nm is None:
                return self.map_local_pointer(s, ea, a)
            t = self.orig.ind.get((s.sectname, nm))
            if t is None:
                d = self.orig.unique(nm)
                if d is not None:
                    if s.sectname == "__jump_table" or "stub" in s.sectname:
                        # the linker sends a call through the stub of a
                        # function defined in the image straight to it
                        return d + (a - ea)
                    return self.find_pointer(s, d, a - ea)
            return None if t is None else t + (a - ea)
        # named data
        sl = self.syms.get(s.index, [])
        i = bisect.bisect_right(sl, (a, "￿")) - 1
        if i >= 0:
            v, nm = sl[i]
            t = self.orig.unique(nm)
            if t is None and nm in self.orig.cands:
                t = self.by_symtab(nm)
            if t is None:
                t = self.dup.get((s.sectname, nm, getattr(self, "obj", None)))
            if t is None and nm in self.orig.cands:
                t = self.near_unique(s, nm, v)
            if t is not None:
                return t + (a - v)
        if s.sectname in ENTRY:
            return self.map_entry(s, a, ENTRY[s.sectname])
        t = self.map_table(s, a)
        if t is None:
            t = self.map_content(s, a)
        return t

    def map_entry(self, s, a, size):
        """Fixed-size Objective-C records (CFString constants, selector and
        class references): relocate the record, find it in the original."""
        if s.offset == 0:
            return None
        ea = s.addr + (a - s.addr) // size * size
        rel = {s.addr + r.address: r for r in self.relocs[s.index] if not r.scattered and r.length == 4}
        rec = bytearray(self.o.data[s.offset + ea - s.addr:s.offset + ea - s.addr + size])
        for k in range(0, size, 4):
            if ea + k in rel:
                r = rel[ea + k]
                if r.extern:
                    sy = self.o.symbols[r.symbolnum]
                    t = self.orig.unique(sy.name)
                    if t is None and not sy.defined:
                        t = 0     # imported: the image leaves it for dyld
                else:
                    t = self.map(struct.unpack("<I", bytes(rec[k:k + 4]))[0])
                if t is None:
                    return None
                rec[k:k + 4] = struct.pack("<I", t)
        os_ = self.orig.sect_by_name.get((s.segname, s.sectname))
        if os_ is None:
            return None
        raw = self.b.data[os_.offset:os_.offset + os_.size]
        hits = []
        p = raw.find(bytes(rec))
        while p >= 0:
            if p % 4 == 0:
                hits.append(os_.addr + p)
            p = raw.find(bytes(rec), p + 1)
        if not hits:
            return None
        h = getattr(self, "hint", None)
        if len(hits) > 1 and h is not None and (h - (a - ea)) in hits:
            self.content_hits += 1
            return h
        return hits[0] + (a - ea) if len(hits) == 1 else None

    def by_symtab(self, nm):
        """A repeated local name: the linker writes each input file's local
        symbols as one run in the symbol table, so take the copy whose
        symbol-table index is nearest this object's own local functions."""
        b = self.b
        if not hasattr(self, "_symidx"):
            self._symidx = {}
            for i, sy in enumerate(b.symbols):
                if sy.defined:
                    self._symidx.setdefault((sy.name, sy.value), i)
            self._byname = {}
            for i, sy in enumerate(b.symbols):
                if sy.defined and not sy.external:
                    self._byname.setdefault(sy.name, []).append(i)
        idx = []
        for row in self.rows:
            if row["addr"] is None or row["sym"] not in self.orig.cands:
                continue
            if len(self.orig.cands[row["sym"]]) < 2:
                continue        # a local name shared by files sits in this file's run
            i = self._symidx.get((row["sym"], row["addr"]))
            if i is not None and not b.symbols[i].external:
                idx.append(i)
        if not idx or nm not in self._byname:
            return None
        idx.sort()
        mid = idx[len(idx) // 2]
        # a file's local data symbols come before its functions in the run,
        # so a copy just before the anchor belongs to it, one after to the
        # next file
        before = [k for k in self._byname[nm] if k < mid]
        i = max(before) if before else min(self._byname[nm], key=lambda k: abs(k - mid))
        if abs(i - mid) > 400:
            return None
        return b.symbols[i].value

    def near_unique(self, s, nm, v):
        """A repeated name: take the original copy nearest to where a
        uniquely named data symbol of this object says the object's data
        landed, same section first, then any data section."""
        cands = self.orig.cands[nm]
        best = None
        for same in (True, False):
            for sec_index, lst in self.syms.items():
                sec = self.o.sections[sec_index - 1]
                if sec.sectname in compare.CODE or (same and sec_index != s.index):
                    continue
                if not same and sec.segname != s.segname:
                    continue
                for v2, n2 in lst:
                    a2 = self.orig.unique(n2)
                    if a2 is None:
                        continue
                    guess = a2 + (v - v2) if same else a2
                    c = min(cands, key=lambda x: abs(x - guess))
                    if best is None or abs(c - guess) < best[0]:
                        best = (abs(c - guess), c)
            if best is not None:
                return best[1]
        return None

    def map_content(self, s, a):
        """Unnamed constant data without relocations: the bytes from `a` to
        the end of the section, found once in the original's section."""
        if s.offset == 0 or s.size == 0:
            return None
        stop = s.end
        for r in self.relocs[s.index]:
            ra = s.addr + r.address
            if a <= ra < stop:
                stop = ra
        want = self.o.data[s.offset + a - s.addr:s.offset + stop - s.addr]
        if len(want) < 4:
            return None
        os_ = self.orig.sect_by_name.get((s.segname, s.sectname))
        if os_ is None:
            return None
        raw = self.b.data[os_.offset:os_.offset + os_.size]
        p = raw.find(want)
        if p < 0:
            return None
        if raw.find(want, p + 1) < 0:
            return os_.addr + p
        # identical copies (the linker does not merge __const): any of them
        # holds the same bytes; take the one the original uses if it is one
        h = getattr(self, "hint", None)
        if h is not None and os_.addr <= h < os_.end and raw[h - os_.addr:h - os_.addr + len(want)] == want:
            self.content_hits += 1
            return h
        return None

    def find_pointer(self, s, target, extra):
        """Address of the original pointer entry holding `target`."""
        os_ = self.orig.sect_by_name.get((s.segname, s.sectname))
        if os_ is None:
            return None
        raw = self.b.data[os_.offset:os_.offset + os_.size]
        want = struct.pack("<I", target)
        p = raw.find(want)
        while p >= 0 and p % 4:
            p = raw.find(want, p + 1)
        return None if p < 0 else os_.addr + p + extra

    def map_local_pointer(self, s, ea, a):
        """A non-lazy pointer to a local symbol: find the original pointer
        whose contents are the mapped target."""
        val = struct.unpack("<I", self.o.data[s.offset + ea - s.addr:s.offset + ea - s.addr + 4])[0]
        t = self.map(val)
        if t is None:
            return None
        os_ = self.orig.sect_by_name.get((s.segname, s.sectname))
        if os_ is None:
            return None
        raw = self.b.data[os_.offset:os_.offset + os_.size]
        want = struct.pack("<I", t)
        p = raw.find(want)
        while p >= 0 and p % 4:
            p = raw.find(want, p + 1)
        return None if p < 0 else os_.addr + p + (a - ea)

    def map_table(self, s, a):
        """Unnamed data, such as a switch jump table: relocate the run of
        relocated words starting at `a`, then find it in the original's
        section of the same name."""
        if s.offset == 0:
            return None
        rel = {s.addr + r.address: r for r in self.relocs[s.index] if not r.scattered and r.length == 4}
        words = []
        p = a
        while p in rel:
            v = struct.unpack("<I", self.o.data[s.offset + p - s.addr:s.offset + p - s.addr + 4])[0]
            t = self.map(v)
            if t is None:
                return None
            words.append(t)
            p += 4
        if not words:
            return None
        os_ = self.orig.sect_by_name.get((s.segname, s.sectname))
        if os_ is None:
            return None
        raw = self.b.data[os_.offset:os_.offset + os_.size]
        want = struct.pack("<%dI" % len(words), *words)
        p = raw.find(want)
        if p < 0 or raw.find(want, p + 1) >= 0:
            return None
        return os_.addr + p

    # ---- one function ---------------------------------------------------------
    def relink(self, row):
        """Bytes of one matched function placed at its original address, or
        (None, reason)."""
        o = self.o
        sect, start, n, addr = row["sect"], row["start"], row["n"], row["addr"]
        delta = addr - start
        out = bytearray(o.data[sect.offset + start - sect.addr:sect.offset + start - sect.addr + n])
        covered = bytearray(n)
        rs = self.relocs[sect.index]
        k = 0
        while k < len(rs):
            r = rs[k]
            k += 1
            pair = None
            if r.scattered and r.type in (2, 4) and k < len(rs) and rs[k].type == 1:
                pair = rs[k]
                k += 1
            off = sect.addr + r.address - start
            if not 0 <= off < n:
                continue
            if r.length != 4:
                return None, f"reloc length {r.length} at +{off:#x}"
            for q in range(4):
                if off + q < n:
                    covered[off + q] = 1
            F = struct.unpack("<i", bytes(out[off:off + 4]))[0]
            P = sect.addr + r.address
            if pair is not None:
                B = self.map(pair.value)
                if B is not None:
                    ob = struct.unpack("<i", self.b.read(addr + off, 4))[0]
                    self.hint = B + ob - (F - (r.value - pair.value))
                A = self.map(r.value)
                self.hint = None
                if A is None or B is None:
                    return None, f"sectdiff target unknown at +{off:#x}"
                new = F + (A - r.value) - (B - pair.value)
            elif r.scattered:
                if r.type != 0:
                    return None, f"scattered type {r.type} at +{off:#x}"
                V = self.map(r.value)
                if V is None:
                    return None, f"scattered target {r.value:#x} unknown at +{off:#x}"
                new = F + (V - r.value) - (delta if r.pcrel else 0)
            elif r.extern:
                nm = o.symbols[r.symbolnum].name
                S = self.orig.unique(nm)
                if S is None:
                    sy = o.symbols[r.symbolnum]
                    if sy.defined:
                        S = self.map(sy.value)
                if S is None:
                    return None, f"extern {nm} unknown at +{off:#x}"
                if r.pcrel:
                    # the object holds the addend relative to the site; S is
                    # added and the site's own move taken off
                    new = F + S - delta
                else:
                    new = F + S
            else:
                T = (P + 4 + F) if r.pcrel else (F & 0xFFFFFFFF)
                ob = struct.unpack("<i", self.b.read(addr + off, 4))[0]
                self.hint = (addr + off + 4 + ob) if r.pcrel else (ob & 0xFFFFFFFF)
                T2 = self.map(T)
                self.hint = None
                if T2 is None:
                    return None, f"target {T:#x} unknown at +{off:#x}"
                new = (T2 - (P + delta + 4)) if r.pcrel else T2
            out[off:off + 4] = struct.pack("<I", new & 0xFFFFFFFF)
        # calls and jumps to other functions in the same section carry no
        # relocation: the assembler fixed them; move them with the target
        fl = self.fstarts.get(sect.index, [])
        starts = {f[0] for f in fl}
        for p in range(n):
            op = out[p]
            if op in (0xE8, 0xE9):
                w = 5
            elif op == 0x0F and p + 1 < n and 0x80 <= out[p + 1] <= 0x8F:
                w = 6
            else:
                continue
            if p + w > n or any(covered[p:p + w]):
                continue
            d = struct.unpack("<i", bytes(out[p + w - 4:p + w]))[0]
            T = start + p + w + d
            if T == start or T not in starts or (start <= T < start + n):
                continue
            T2 = self.map(T)
            if T2 is None:
                continue
            out[p + w - 4:p + w] = struct.pack("<i", T2 - (addr + p + w))
        return bytes(out), None


def main(argv):
    verbose = "-v" in argv
    args = [a for a in argv if a != "-v"]
    build, orig_path, out_path = args[0], args[1], args[2]
    only = set(args[3:])
    L = Linker(orig_path)
    b = L.b
    image = bytearray(b.data)
    done = {}        # original address -> (obj, name)
    bad = []
    skipped = []
    objs = sorted(glob.glob(os.path.join(build, "**", "*.o"), recursive=True))
    L.pair_duplicates(objs)
    for obj in objs:
        if only and os.path.relpath(obj, build).replace("\\", "/") not in only:
            continue
        rows = L.load(obj)
        L.obj = obj
        for row in rows:
            if row["status"] != "MATCH" or row["addr"] in done:
                continue
            code, why = L.relink(row)
            rel = os.path.relpath(obj, build).replace("\\", "/")
            if code is None:
                skipped.append((rel, row["name"], why))
                continue
            orig = b.read(row["addr"], len(code))
            done[row["addr"]] = (rel, row["name"])
            if code != orig:
                i = next(k for k in range(len(code)) if code[k] != orig[k])
                bad.append((rel, row["name"], i))
            for s in b.sections:
                if s.addr <= row["addr"] < s.end and s.offset:
                    fo = s.offset + row["addr"] - s.addr
                    image[fo:fo + len(code)] = code
                    break
    open(out_path, "wb").write(image)
    nbytes = 0
    for a in done:
        nbytes += L.orig.funcs[a].size if a in L.orig.funcs else 0
    code_total = sum(s.size for s in b.sections if s.sectname in compare.CODE)
    for rel, name, i in bad:
        print(f"WRONG   {rel} {name} first difference at +{i:#x}")
    if verbose:
        for rel, name, why in skipped:
            print(f"SKIP    {rel} {name} {why}")
    same = image == bytearray(b.data)
    print(f"== relinked {len(done)} functions ({nbytes} of {code_total} code bytes, "
          f"{100.0 * nbytes / code_total:.1f}%), {len(bad)} wrong, {len(skipped)} not relinkable")
    print(f"== output {'identical to' if same else 'DIFFERS from'} the original: {out_path}")
    print(f"== {L.content_hits} references to repeated constants checked by content, not address")
    return 0 if not bad else 1


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1:]))
