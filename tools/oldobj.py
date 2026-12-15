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

Usage: python tools/oldobj.py <in.o> <out.o> [<in.s>]
Without <in.s>, step 2 is skipped; the script fails if the object has
indirect sections whose entries are not already in one run each.
"""
import os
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


def main(argv):
    if len(argv) not in (3, 4):
        sys.exit(__doc__)
    with open(argv[1], "rb") as f:
        data = f.read()
    with open(argv[2], "wb") as f:
        f.write(convert(data, argv[3] if len(argv) == 4 else None))


if __name__ == "__main__":
    main(sys.argv)
