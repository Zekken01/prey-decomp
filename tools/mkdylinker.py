"""Write a stand-in for Apple's /usr/lib/dyld for classic ld to link against.

Apple's Csu Makefile builds crt1.o with /usr/lib/dyld on the ld command line;
ld copies that file's LC_ID_DYLINKER into the output as LC_LOAD_DYLINKER,
which makes the executable load through dyld (MH_DYLDLINK). The 10.4u SDK
does not ship dyld, so this writes an i386 MH_DYLINKER file whose only load
command is LC_ID_DYLINKER /usr/lib/dyld.

Usage: python tools/mkdylinker.py <out>
"""
import struct
import sys

MH_MAGIC, CPU_TYPE_I386, CPU_SUBTYPE_I386_ALL = 0xFEEDFACE, 7, 3
MH_DYLINKER, LC_ID_DYLINKER = 7, 0xF


def build(name=b"/usr/lib/dyld"):
    body = name + b"\0"
    size = (12 + len(body) + 3) & ~3          # dylinker_command, 4-byte aligned
    cmd = struct.pack("<3I", LC_ID_DYLINKER, size, 12) + body.ljust(size - 12, b"\0")
    hdr = struct.pack("<7I", MH_MAGIC, CPU_TYPE_I386, CPU_SUBTYPE_I386_ALL,
                      MH_DYLINKER, 1, len(cmd), 0)
    return hdr + cmd


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as f:
        f.write(build())
