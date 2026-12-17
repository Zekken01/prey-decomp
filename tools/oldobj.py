"""Make an LLVM-assembled i386 Mach-O object look like one from Apple's 2006
assembler, so cctools-622.5.1 classic ld links it correctly.

1. Drop the LC_VERSION_MIN_MACOSX / LC_BUILD_VERSION load commands that
   classic ld does not know.
2. Rewrite the indirect symbol table. LLVM writes its entries in directive
   order, mixing the __jump_table and __pointers entries, and sets each
   section's reserved1 to the index of its first entry. Classic ld reads a
   section's entries as one run from reserved1, so it would bind stubs and
   pointers to the wrong symbols. Apple's assembler kept each section's
   entries together; the order of each section's entries comes from the
   .indirect_symbol lines in the assembly the object was made from.

3. With <orig>, put the local symbols in the order the original binary
   lists them: classic ld keeps each object's order, and LLVM orders them
   differently from Apple's assembler.

Usage: python tools/oldobj.py <in.o> <out.o> [<in.s> [<orig>]]
Without <in.s>, step 2 is skipped; the script fails if the object has
indirect sections whose entries are not already in one run each.
"""
import os
import re
import struct
import sys

DROP = {0x24, 0x32}             # LC_VERSION_MIN_MACOSX, LC_BUILD_VERSION
LC_SEGMENT, LC_SYMTAB, LC_DYSYMTAB = 0x1, 0x2, 0xB
INDIRECT_TYPES = {6, 7, 8}      # non-lazy pointers, lazy pointers, symbol stubs
INDIRECT_SYMBOL_LOCAL = 0x80000000


def stub_order(spath):
    """Section name -> symbol names, in .indirect_symbol order."""
    out, cur = {}, None
    for line in open(spath, encoding="latin1"):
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


def convert(data, spath=None):
    out = bytearray(data)
    magic, cpu, sub, ftype, ncmds, sizeofcmds, flags = struct.unpack_from("<7I", data, 0)
    if magic != 0xFEEDFACE:
        raise ValueError("not a 32-bit little-endian Mach-O object")
    hdr, off, kept, dropped = 28, 28, [], 0
    sects, symtab, dysym = [], None, None   # (offset of section header in kept cmds, ...)
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<2I", data, off)
        if cmd in DROP:
            dropped += size
        else:
            at = sum(len(k) for k in kept)
            if cmd == LC_SEGMENT:
                nsects = struct.unpack_from("<I", data, off + 48)[0]
                for i in range(nsects):
                    so = off + 56 + 68 * i
                    sectname = data[so:so + 16].rstrip(b"\0").decode()
                    addr, ssize = struct.unpack_from("<2I", data, so + 32)
                    sflags, r1, r2 = struct.unpack_from("<3I", data, so + 56)
                    sects.append((at + 56 + 68 * i, sectname, ssize, sflags & 0xFF, r1, r2))
            elif cmd == LC_SYMTAB:
                symtab = struct.unpack_from("<4I", data, off + 8)
            elif cmd == LC_DYSYMTAB:
                dysym = (at, struct.unpack_from("<18I", data, off + 8))
            kept.append(bytearray(data[off:off + size]))
        off += size
    cmds = bytearray(b"".join(kept))

    ind = [s for s in sects if s[3] in INDIRECT_TYPES]
    if ind and dysym:
        _, d = dysym
        indoff, nind = d[12], d[13]
        table = list(struct.unpack_from("<%dI" % nind, data, indoff))
        if spath is None:
            pos = 0
            for _, name, ssize, typ, r1, r2 in sorted(ind, key=lambda s: s[4]):
                if r1 != pos:
                    raise ValueError("indirect entries are not contiguous; pass the .s file")
                pos += ssize // (r2 if typ == 8 else 4)
        else:
            symoff, nsyms, stroff, _ = symtab
            index, local = {}, set()
            for i in range(nsyms):
                strx, ntype = struct.unpack_from("<IB", data, symoff + 12 * i)
                end = data.index(b"\0", stroff + strx)
                name = data[stroff + strx:end].decode("latin1")
                index.setdefault(name, i)
                if (ntype & 0x0E) == 0x0E and not ntype & 0x01:
                    local.add(name)
            order = stub_order(spath)
            new, pos = [], 0
            for hoff, name, ssize, typ, r1, r2 in sorted(ind, key=lambda s: s[4]):
                n = ssize // (r2 if typ == 8 else 4)
                names = order.get(name, [])
                if len(names) != n:
                    raise ValueError("%s: %d entries, %d in %s" % (name, n, len(names), spath))
                for nm in names:
                    if nm in index and nm not in local:
                        new.append(index[nm])
                    elif nm in local and typ == 6:
                        new.append(INDIRECT_SYMBOL_LOCAL)
                    elif nm in local and typ == 8:
                        # a stub for a static function (SecuROM's -O0 PIC code)
                        new.append(index[nm])
                    else:
                        raise ValueError("%s: no symbol %s" % (name, nm))
                struct.pack_into("<I", cmds, hoff + 60, pos)     # reserved1
                pos += n
            if sorted(new) != sorted(table):
                raise ValueError("rebuilt indirect table differs in content from the original")
            struct.pack_into("<%dI" % nind, out, indoff, *new)

    struct.pack_into("<7I", out, 0, magic, cpu, sub, ftype, len(kept), len(cmds), flags)
    # Section and symbol data sit at fixed file offsets after the load
    # commands, so the freed space is zero padding and nothing else moves.
    out[hdr:hdr + sizeofcmds] = bytes(cmds) + b"\0" * dropped
    return bytes(out)


def orig_locals(path):
    """The original's local symbol names, in symbol table order (cached)."""
    cache = path + ".locals.txt"
    if os.path.exists(cache) and os.path.getmtime(cache) >= os.path.getmtime(path):
        return open(cache, encoding="latin1").read().split("\n")
    data = open(path, "rb").read()
    ncmds, off = struct.unpack_from("<I", data, 16)[0], 28
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<2I", data, off)
        if cmd == LC_SYMTAB:
            symoff, nsyms, stroff, _ = struct.unpack_from("<4I", data, off + 8)
        elif cmd == LC_DYSYMTAB:
            il, nl = struct.unpack_from("<2I", data, off + 8)
        off += size
    out = []
    for i in range(il, il + nl):
        strx = struct.unpack_from("<I", data, symoff + 12 * i)[0]
        out.append(data[stroff + strx:data.index(b"\0", stroff + strx)].decode("latin1"))
    try:
        open(cache, "w", encoding="latin1").write("\n".join(out))
    except OSError:
        pass
    return out


def reorder_locals(data, orig):
    buf = bytearray(data)
    ncmds = struct.unpack_from("<I", data, 16)[0]
    off, sects, symtab, dysym = 28, [], None, None
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<2I", data, off)
        if cmd == LC_SEGMENT:
            for i in range(struct.unpack_from("<I", data, off + 48)[0]):
                so = off + 56 + 68 * i
                sects.append(struct.unpack_from("<2I", data, so + 48))   # reloff, nreloc
        elif cmd == LC_SYMTAB:
            symtab = struct.unpack_from("<4I", data, off + 8)
        elif cmd == LC_DYSYMTAB:
            dysym = struct.unpack_from("<18I", data, off + 8)
        off += size
    if not symtab or not dysym:
        return data
    symoff, nsyms, stroff, _ = symtab
    il, nl = dysym[0], dysym[1]
    if nl < 2:
        return data
    names = []
    for i in range(il, il + nl):
        strx = struct.unpack_from("<I", data, symoff + 12 * i)[0]
        names.append(data[stroff + strx:data.index(b"\0", stroff + strx)].decode("latin1"))
    ref = orig_locals(orig)
    where = {}
    for k, n in enumerate(ref):
        where.setdefault(n, []).append(k)
    # names the original has once fix this object's place in its table; a
    # name in many objects (___tcf_0) takes its copy inside that place
    uniq = [where[n][0] for n in names if len(where.get(n, [])) == 1]
    if not uniq:
        return data
    lo, hi = min(uniq), max(uniq)
    # GCC numbers function-local statics and promoted constants by a counter
    # of the declarations it has seen (name.1234): a number that depends on
    # every header line before it. Such a name takes the original's number:
    # the k-th unmatched `base.N` here is the k-th unmatched one in the
    # original's place for this object.
    NUM = re.compile(r"^(.+)\.(\d+)$")
    used = {n for n in names if n in where}
    pool = {}
    for k in range(max(0, lo - nl), min(len(ref), hi + nl + 1)):
        m = NUM.match(ref[k])
        if m and ref[k] not in used:
            pool.setdefault(m.group(1), []).append(ref[k])
    for k, n in enumerate(names):
        m = NUM.match(n)
        if n in where or not m or not pool.get(m.group(1)):
            continue
        new = pool[m.group(1)].pop(0)
        if len(new) != len(n):
            continue
        strx = struct.unpack_from("<I", data, symoff + 12 * (il + k))[0]
        buf[stroff + strx:stroff + strx + len(n)] = new.encode("latin1")
        names[k] = new
    data = bytes(buf)
    key, last = [], -1
    for k, n in enumerate(names):
        c = [x for x in where.get(n, []) if lo <= x <= hi]
        if len(c) >= 1:
            last = min(c, key=lambda x: abs(x - last)) if len(c) > 1 else c[0]
        key.append((last, k))
    order = sorted(range(nl), key=lambda k: key[k])
    if order == list(range(nl)):
        return data
    remap = {il + old: il + new for new, old in enumerate(order)}
    for new, old in enumerate(order):
        buf[symoff + 12 * (il + new):symoff + 12 * (il + new) + 12] = \
            data[symoff + 12 * (il + old):symoff + 12 * (il + old) + 12]
    for reloff, nreloc in sects:
        for r in range(nreloc):
            a, info = struct.unpack_from("<2I", data, reloff + 8 * r)
            if a & 0x80000000 or not (info >> 27) & 1:
                continue                # scattered, or section-based
            sym = info & 0xFFFFFF
            if sym in remap:
                struct.pack_into("<I", buf, reloff + 8 * r + 4, (info & ~0xFFFFFF) | remap[sym])
    indoff, nind = dysym[12], dysym[13]
    for k in range(nind):
        v = struct.unpack_from("<I", data, indoff + 4 * k)[0]
        if v in remap:
            struct.pack_into("<I", buf, indoff + 4 * k, remap[v])
    return bytes(buf)


def main(argv):
    if len(argv) not in (3, 4, 5):
        sys.exit(__doc__)
    with open(argv[1], "rb") as f:
        data = f.read()
    with open(argv[2], "wb") as f:
        out = convert(data, argv[3] if len(argv) >= 4 else None)
        if len(argv) == 5:
            out = reorder_locals(out, argv[4])
        f.write(out)


if __name__ == "__main__":
    main(sys.argv)
