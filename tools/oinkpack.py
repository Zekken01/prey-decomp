"""Rebuild the engine's __OINK segment from source and compare it with the
original's.

__OINK is what SecuROM's protection tool made of two programs: the loader
(tools/oinkloaderlink.sh links it from src/oink at the default base) and the
SecuROM bundle (tools/oinklink.sh). The tool:
  - copied the loader's memory image to 0x28cb000, 0x28ca000 above its link
    address, cleared its Mach-O header but for the end of the LC_UNIXTHREAD
    state, and moved the non-lazy pointers (to the loader's own commons) up
    by the same amount;
  - pointed crt1.o's jump through dyld_func_lookup_pointer at the engine's
    own (__DATA,__dyld) slot, since the loader never gets one from dyld;
  - put the bundle at 0x28d1000, followed by its last string-table byte and
    the 48-byte block do_main() is passed (struct checkParams in
    src/oink/securom/securom.h), and triple-DES encrypted, in CBC mode with
    a zero IV, the bundle and the first 32 bytes of that block. The block's
    last 16 bytes, its checker key, stay in the clear: the DES keys are read
    from them (loader.c).
The block is SecuROM's data for this title, not code; it is in
config/oink/checkparams.txt.

Usage: python -I tools/oinkpack.py [orig/PREY_i386] [engine __dyld address]
Writes build/oink/oink.rebuilt.bin and compares it with the original's __OINK.
"""
import os
import struct
import sys

from Crypto.Cipher import DES

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO  # noqa: E402

VM = 0x28cb000
SLIDE = VM - 0x1000
THREAD_END = 0x640      # where the original's load commands end (its LC_UNIXTHREAD)
CRT1_DYLD_JMP = 0x2476  # crt1.o: jmp *dyld_func_lookup_pointer, operand


def segment(d, name):
    n, off = struct.unpack_from("<I", d, 16)[0], 28
    for _ in range(n):
        c, size = struct.unpack_from("<2I", d, off)
        if c == 1 and d[off + 8:off + 24].rstrip(b"\0") == name:
            return struct.unpack_from("<4I", d, off + 24)
        off += size
    sys.exit("oinkpack: no %s segment" % name.decode())


def checkparams(path):
    """config/oink/checkparams.txt: "field value" lines, # comments"""
    f = {}
    for line in open(path):
        line = line.split("#")[0].split()
        if len(line) == 2:
            f[line[0]] = line[1]
    return (struct.pack("<4I", *(int(f[k], 0) for k in ("unknown0", "mode", "base", "projectID")))
            + bytes.fromhex(f["key_base"]) + bytes.fromhex(f["checker_key"]))


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    orig = argv[1] if len(argv) > 1 else os.path.join(root, "orig/PREY_i386")
    od = open(orig, "rb").read()
    vm, vs, fo, fs = segment(od, b"__OINK")
    want = od[fo:fo + fs]
    # the engine's dyld_func_lookup_pointer: second word of its (__DATA,__dyld)
    e = MachO(orig)
    dyld = int(argv[2], 16) if len(argv) > 2 else \
        [s for s in e.sections if s.sectname == "__dyld"][0].addr + 4

    lpath = os.path.join(root, "build/oink/llink/loader")
    m = MachO(lpath)
    ld = open(lpath, "rb").read()
    seg = bytearray(fs)
    for s in m.sections:
        if s.offset and s.size:
            o = s.addr + SLIDE - VM
            seg[o:o + s.size] = ld[s.offset:s.offset + s.size]
    # the cleared header keeps the end of the thread state: eip, cs, ds, es
    nc = struct.unpack_from("<I", ld, 16)[0]
    off = 28
    for _ in range(nc):
        c, size = struct.unpack_from("<2I", ld, off)
        if c == 5:  # LC_UNIXTHREAD
            seg[THREAD_END - 16:THREAD_END] = ld[off + size - 24:off + size - 8]
        off += size
    for s in m.sections:
        if s.sectname == "__pointers":
            o = s.addr + SLIDE - VM
            for i in range(0, s.size, 4):
                v = struct.unpack_from("<I", seg, o + i)[0]
                if v:
                    struct.pack_into("<I", seg, o + i, v + SLIDE)
    struct.pack_into("<I", seg, CRT1_DYLD_JMP - 0x1000, dyld)

    # the payload: our bundle, encrypted with the title's keys
    data = 0x28ce000 - VM
    payload, length = struct.unpack_from("<2I", seg, data + 0x10)
    p = payload - VM
    params = checkparams(os.path.join(root, "config/oink/checkparams.txt"))
    k1, k2, k3 = (bytes(params[32 + i:40 + i]) for i in range(3))
    bundle = open(os.path.join(root, "build/oink/link/payload.bundle"), "rb").read()
    plain = bundle[:length + 1] + bytes(params[:32])
    plain += bytes(-len(plain) % 8)
    e1 = DES.new(k1, DES.MODE_ECB).encrypt
    d2 = DES.new(k2, DES.MODE_ECB).decrypt
    e3 = DES.new(k3, DES.MODE_ECB).encrypt
    prev = bytes(8)
    out = bytearray()
    for i in range(0, length + 0x21, 8):
        x = bytes(a ^ b for a, b in zip(plain[i:i + 8], prev))
        prev = e3(d2(e1(x)))
        out += prev
    seg[p:p + len(out)] = out
    seg[p + length + 0x21:p + length + 0x31] = params[32:48]

    open(os.path.join(root, "build/oink/oink.rebuilt.bin"), "wb").write(seg)
    diff = [i for i in range(fs) if seg[i] != want[i]]
    if not diff:
        print("oinkpack: __OINK rebuilt byte-identical (%d bytes)" % fs)
    else:
        print("oinkpack: %d bytes differ, first at segment offset %#x" % (len(diff), diff[0]))
    return 0 if not diff else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
