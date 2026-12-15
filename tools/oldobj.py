"""Make an LLVM-assembled i386 Mach-O object look like one from Apple's 2006
assembler, so cctools-622.5.1 classic ld accepts it: drop the
LC_VERSION_MIN_MACOSX / LC_BUILD_VERSION load commands that ld does not know.

Usage: python tools/oldobj.py <in.o> <out.o>
"""
import struct
import sys

DROP = {0x24, 0x32}   # LC_VERSION_MIN_MACOSX, LC_BUILD_VERSION


def convert(data):
    magic, cpu, sub, ftype, ncmds, sizeofcmds, flags = struct.unpack_from("<7I", data, 0)
    if magic != 0xFEEDFACE:
        raise ValueError("not a 32-bit little-endian Mach-O object")
    hdr = 28
    off, kept, dropped = hdr, [], 0
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<2I", data, off)
        if cmd in DROP:
            dropped += size
        else:
            kept.append(data[off:off + size])
        off += size
    cmds = b"".join(kept)
    out = bytearray(data)
    struct.pack_into("<7I", out, 0, magic, cpu, sub, ftype, len(kept), len(cmds), flags)
    # Section and symbol data sit at fixed file offsets after the load
    # commands, so the freed space is zero padding and nothing else moves.
    out[hdr:hdr + sizeofcmds] = cmds + b"\0" * dropped
    return bytes(out)


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    with open(argv[1], "rb") as f:
        data = f.read()
    with open(argv[2], "wb") as f:
        f.write(convert(data))


if __name__ == "__main__":
    main(sys.argv)
