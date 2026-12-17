"""Wrap the __OINK loader program in a Mach-O file with symbols, so that
tools/compare.py can score the loader's decompilation (src/oink/loader/).

The loader was copied into __OINK without its Mach-O header or symbol table.
This writes build/oink/loader.macho: one __TEXT segment at the loader's own
address holding the whole segment from build/oink/oink.bin, with __text and
__cstring sections and the function names in config/oink/loader.txt
("address name" per line, # comments).

Usage: python -I tools/oinkloader.py
"""
import os
import struct

VM = 0x28cb000
TEXT = (0x28cc314, 0x28cdca8)  # then 4 bytes of padding
CSTRING = (0x28cdcac, 0x28cdea8)


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    seg = open(os.path.join(root, "build/oink/oink.bin"), "rb").read()
    syms = []
    for line in open(os.path.join(root, "config/oink/loader.txt")):
        line = line.split("#")[0].split()
        if len(line) == 2:
            syms.append((int(line[0], 16), line[1]))
    syms.sort()
    base = 0x1000  # file offset of the segment
    ncmds, sects = 2, [("__text", TEXT, 0x80000400), ("__cstring", CSTRING, 2)]
    segcmd = struct.pack("<2I16s8I", 1, 56 + 68 * len(sects), b"__TEXT", VM, len(seg), base, len(seg), 7, 5, len(sects), 0)
    for name, (lo, hi), flags in sects:
        segcmd += struct.pack("<16s16s9I", name.encode(), b"__TEXT", lo, hi - lo, base + lo - VM, 2, 0, 0, flags, 0, 0)
    strtab = b"\0"
    nl = b""
    for addr, name in syms:
        sect = 1 if TEXT[0] <= addr < TEXT[1] else 2
        nl += struct.pack("<IBBhI", len(strtab), 0x0f, sect, 0, addr)
        # "=name" is a symbol without C's leading underscore (assembly labels)
        strtab += (name[1:] if name.startswith("=") else "_" + name).encode() + b"\0"
    symoff = base + len(seg)
    stroff = symoff + len(nl)
    symtab = struct.pack("<6I", 2, 24, symoff, len(syms), stroff, len(strtab))
    hdr = struct.pack("<7I", 0xfeedface, 7, 3, 2, ncmds, len(segcmd) + len(symtab), 0)
    out = hdr + segcmd + symtab
    out += bytes(base - len(out)) + seg + nl + strtab
    open(os.path.join(root, "build/oink/loader.macho"), "wb").write(out)
    print("loader.macho: %d symbols" % len(syms))


if __name__ == "__main__":
    main()
