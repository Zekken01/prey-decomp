"""Unpack the engine's __OINK segment (SecuROM for Mac) for study.

__OINK holds a small loader program and a triple-DES encrypted Mach-O bundle.
The loader (see src/oink/loader.c) decrypts the bundle in place, links it with
NSLinkModule and calls its do_main; the keys are stored in the segment itself,
right after the encrypted data.

This writes, from the user's own original binary (never committed):
  build/oink/oink.bin         the raw segment
  build/oink/loader.bin       the loader program's __text, at its own address
  build/oink/payload.bundle   the decrypted SecuROM bundle

Usage: python -I tools/oinkextract.py [orig/PREY_i386] [build/oink]
Needs pycryptodome (Crypto.Cipher.DES).
"""
import os
import struct
import sys

from Crypto.Cipher import DES

LC_SEGMENT = 1


def segment(d, name):
    n, off = struct.unpack_from("<I", d, 16)[0], 28
    for _ in range(n):
        c, size = struct.unpack_from("<2I", d, off)
        if c == LC_SEGMENT and d[off + 8:off + 24].rstrip(b"\0") == name:
            return struct.unpack_from("<4I", d, off + 24)
        off += size
    sys.exit("oinkextract: no %s segment" % name.decode())


def main(argv):
    orig = argv[1] if len(argv) > 1 else "orig/PREY_i386"
    out = argv[2] if len(argv) > 2 else "build/oink"
    d = open(orig, "rb").read()
    vm, vs, fo, fs = segment(d, b"__OINK")
    seg = d[fo:fo + fs]
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "oink.bin"), "wb").write(seg)

    # the loader's data block: argc/argv/envp/progname, then payload address
    # and length, the __mod_init_func slot it took over, and that slot's
    # original value (see loader.c)
    data = 0x28ce000 - vm
    payload, length = struct.unpack_from("<2I", seg, data + 0x10)
    slot, saved = struct.unpack_from("<2I", seg, data + 0x18)
    text_lo, text_hi = 0x28cc314 - vm, 0x28cdea8 - vm
    open(os.path.join(out, "loader.bin"), "wb").write(seg[text_lo:text_hi])

    p = payload - vm
    end = p + length
    # three overlapping 8-byte keys, 0x21 bytes past the data
    k1, k2, k3 = (seg[end + 0x21 + i:end + 0x29 + i] for i in range(3))
    # des3_cbc runs whole blocks: the last, partial one is decrypted as a
    # full block too, reading one byte past the stored length
    body = seg[p:p + (length + 7) // 8 * 8]
    d1 = DES.new(k3, DES.MODE_ECB).decrypt
    e2 = DES.new(k2, DES.MODE_ECB).encrypt
    d3 = DES.new(k1, DES.MODE_ECB).decrypt
    plain = bytearray()
    prev = bytes(8)
    for i in range(0, len(body), 8):
        c = body[i:i + 8]
        x = d3(e2(d1(c)))
        plain += bytes(a ^ b for a, b in zip(x, prev))
        prev = c
    if plain[:4] != b"\xce\xfa\xed\xfe":
        sys.exit("oinkextract: decrypted data is not a Mach-O file")
    # the string table can end past the decrypted data
    ncmds = struct.unpack_from("<I", plain, 16)[0]
    off, need = 28, len(plain)
    for _ in range(ncmds):
        c, size = struct.unpack_from("<2I", plain, off)
        if c == 2:  # LC_SYMTAB
            stroff, strsize = struct.unpack_from("<2I", plain, off + 16)
            need = max(need, stroff + strsize)
        off += size
    plain += b"\0" * (need - len(plain))
    open(os.path.join(out, "payload.bundle"), "wb").write(plain)
    print("oinkextract: payload 0x%x+0x%x, init slot 0x%x (was 0x%x), bundle %d bytes"
          % (payload, length, slot, saved, len(plain)))


if __name__ == "__main__":
    main(sys.argv)
