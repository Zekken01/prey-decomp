"""Set the dylib time stamps in a linked binary's LC_LOAD_DYLIB commands.

ld copies each dylib's LC_ID_DYLIB time stamp into the output. The originals
carry the stamps of the build machine's system libraries, not the 10.4u
SDK's stubs; config/<module>/dylib_stamps.txt lists them by install name,
with an optional cur=a.b.c column for a current version that differs too.

Usage: python tools/dylibstamp.py <binary> <dylib_stamps.txt>
"""
import struct
import sys

LOADS = {0xC, 0x80000018}       # LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    stamps = {}
    for line in open(argv[2]):
        if line.strip() and not line.startswith("#"):
            p = line.rstrip("\n").split("\t")
            cur = [x[4:] for x in p[2:] if x.startswith("cur=")]
            stamps[p[0]] = (int(p[1]), cur[0] if cur else None)
    d = bytearray(open(argv[1], "rb").read())
    if struct.unpack_from("<I", d, 0)[0] != 0xFEEDFACE:
        sys.exit("not a 32-bit little-endian Mach-O file")
    ncmds = struct.unpack_from("<I", d, 16)[0]
    off, done = 28, set()
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<2I", d, off)
        if cmd in LOADS:
            noff = struct.unpack_from("<I", d, off + 8)[0]
            name = bytes(d[off + noff:off + size]).split(b"\0")[0].decode()
            if name in stamps:
                struct.pack_into("<I", d, off + 12, stamps[name][0])
                if stamps[name][1]:
                    # current version a.b.c, as the build machine's library had it
                    a, b_, c = (int(x) for x in stamps[name][1].split("."))
                    struct.pack_into("<I", d, off + 16, a << 16 | b_ << 8 | c)
                done.add(name)
        off += size
    missing = set(stamps) - done
    if missing:
        sys.exit("not loaded by the binary: " + ", ".join(sorted(missing)))
    open(argv[1], "wb").write(d)


if __name__ == "__main__":
    main(sys.argv)
