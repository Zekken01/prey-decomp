"""Minimal reader for thin 32-bit little-endian (i386) Mach-O files.

Only what the decomp tools need: sections, the symbol table, and a
function list derived from symbol addresses.
"""
import struct
from dataclasses import dataclass

LC_SEGMENT = 0x1
LC_SYMTAB = 0x2
LC_DYSYMTAB = 0xB
INDIRECT_SYMBOL_LOCAL = 0x80000000
INDIRECT_SYMBOL_ABS = 0x40000000
MH_MAGIC = 0xFEEDFACE

N_STAB = 0xE0
N_TYPE = 0x0E
N_SECT = 0x0E
N_EXT = 0x01


@dataclass
class Section:
    index: int  # 1-based, as used by nlist.n_sect
    segname: str
    sectname: str
    addr: int
    size: int
    offset: int
    reloff: int = 0
    nreloc: int = 0
    flags: int = 0
    reserved1: int = 0   # stub and pointer sections: first index in the indirect symbol table
    reserved2: int = 0   # stub sections: size of one entry

    @property
    def end(self):
        return self.addr + self.size


@dataclass
class Symbol:
    name: str
    type: int
    sect: int
    desc: int
    value: int

    @property
    def defined(self):
        return not (self.type & N_STAB) and (self.type & N_TYPE) == N_SECT

    @property
    def external(self):
        return bool(self.type & N_EXT)


@dataclass
class Function:
    addr: int
    size: int
    section: str
    name: str
    aliases: tuple


class MachO:
    def __init__(self, path):
        self.path = path
        self.data = open(path, "rb").read()
        d = self.data
        magic, _cpu, _sub, self.filetype, ncmds, _sz, self.flags = struct.unpack("<IiiIIII", d[:28])
        if magic != MH_MAGIC:  # thin i386 executables, bundles and objects
            raise ValueError(f"{path}: not a thin little-endian 32-bit Mach-O")
        self.sections = []
        self.symbols = []
        self.indirect = []   # indirect symbol table: symbol index, or INDIRECT_SYMBOL_* flags
        p = 28
        for _ in range(ncmds):
            cmd, csz = struct.unpack("<II", d[p:p + 8])
            if cmd == LC_SEGMENT:
                segname = d[p + 8:p + 24].rstrip(b"\0").decode()
                nsects = struct.unpack("<I", d[p + 48:p + 52])[0]
                for s in range(nsects):
                    q = p + 56 + s * 68
                    sectname = d[q:q + 16].rstrip(b"\0").decode()
                    sseg = d[q + 16:q + 32].rstrip(b"\0").decode() or segname
                    addr, size, offset, _align, reloff, nreloc, flags, r1, r2 = struct.unpack("<IIIIIIIII", d[q + 32:q + 68])
                    self.sections.append(Section(len(self.sections) + 1, sseg, sectname, addr, size, offset,
                                                 reloff, nreloc, flags, r1, r2))
            elif cmd == LC_SYMTAB:
                symoff, nsyms, stroff, _strsize = struct.unpack("<IIII", d[p + 8:p + 24])
                for k in range(nsyms):
                    strx, ntype, nsect, ndesc, value = struct.unpack("<IBBhI", d[symoff + k * 12:symoff + k * 12 + 12])
                    end = d.find(b"\0", stroff + strx)
                    self.symbols.append(Symbol(d[stroff + strx:end].decode("latin1"), ntype, nsect, ndesc, value))
            elif cmd == LC_DYSYMTAB:
                ioff, nind = struct.unpack("<II", d[p + 56:p + 64])
                self.indirect = list(struct.unpack("<%dI" % nind, d[ioff:ioff + 4 * nind]))
            p += csz

    def section(self, sectname):
        for s in self.sections:
            if s.sectname == sectname:
                return s
        return None

    def section_bytes(self, sect):
        return self.data[sect.offset:sect.offset + sect.size]

    def functions(self, sectname):
        """Split one code section into functions at symbol addresses.

        Size is the distance to the next symbol address in the section, so
        it includes any alignment padding after the function body.
        """
        sect = self.section(sectname)
        if sect is None:
            return []
        by_addr = {}
        for s in self.symbols:
            if (s.defined and s.sect == sect.index and sect.addr <= s.value < sect.end
                    and not s.name.endswith(".eh")):
                by_addr.setdefault(s.value, []).append(s.name)
        addrs = sorted(by_addr)
        out = []
        for i, a in enumerate(addrs):
            end = addrs[i + 1] if i + 1 < len(addrs) else sect.end
            names = sorted(by_addr[a])
            out.append(Function(a, end - a, sectname, names[0], tuple(names[1:])))
        return out

    def indirect_name(self, sect, addr):
        """Name of the symbol behind the stub or pointer entry at `addr` in
        an indirect section, or None for a local or absolute entry."""
        size = sect.reserved2 if sect.reserved2 else 4
        k = sect.reserved1 + (addr - sect.addr) // size
        if k >= len(self.indirect):
            return None
        i = self.indirect[k]
        if i & (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS):
            return None
        return self.symbols[i].name

    def read(self, addr, size):
        for s in self.sections:
            if s.addr <= addr < s.end and s.offset:
                off = s.offset + (addr - s.addr)
                return self.data[off:off + size]
        raise KeyError(hex(addr))


@dataclass
class Reloc:
    address: int      # offset from the start of the section
    length: int       # bytes patched: 1, 2 or 4
    pcrel: bool
    extern: bool
    type: int
    symbolnum: int    # symbol index if extern, else section number
    scattered: bool
    value: int        # scattered only: address of the referenced item


def relocations(m, sect):
    """Relocation entries of one section of a relocatable object."""
    out = []
    d = m.data
    for k in range(sect.nreloc):
        w0, w1 = struct.unpack("<II", d[sect.reloff + k * 8:sect.reloff + k * 8 + 8])
        if w0 & 0x80000000:
            out.append(Reloc(w0 & 0xFFFFFF, 1 << ((w0 >> 28) & 3), bool((w0 >> 30) & 1), False,
                             (w0 >> 24) & 0xF, 0, True, w1))
        else:
            out.append(Reloc(w0, 1 << ((w1 >> 25) & 3), bool((w1 >> 24) & 1), bool((w1 >> 27) & 1),
                             (w1 >> 28) & 0xF, w1 & 0xFFFFFF, False, 0))
    return out
