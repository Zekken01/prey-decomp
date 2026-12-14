"""Extract one architecture slice from a universal (fat) Mach-O file.

Usage: python tools/thin.py <fat file> <output> [arch]   (arch: i386 (default) or ppc)
"""
import struct
import sys

CPU = {"i386": 7, "ppc": 18}


def main():
    src, dst = sys.argv[1], sys.argv[2]
    want = CPU[sys.argv[3] if len(sys.argv) > 3 else "i386"]
    data = open(src, "rb").read()
    magic, count = struct.unpack(">II", data[:8])
    if magic != 0xCAFEBABE:
        sys.exit("not a universal Mach-O file")
    for i in range(count):
        cputype, _sub, offset, size, _align = struct.unpack(">iiIII", data[8 + i * 20:28 + i * 20])
        if cputype == want:
            open(dst, "wb").write(data[offset:offset + size])
            print("wrote %s (%d bytes)" % (dst, size))
            return
    sys.exit("architecture not found")


if __name__ == "__main__":
    main()
