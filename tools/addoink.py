"""Copy the original engine's __OINK segment into a linked PREY.

PREY_i386 ends with a segment that has no sections, __OINK (94,376 bytes),
added after the link: its contents are a packed payload plus strings for a
loader that links a module from memory, so it is not compiled code and there
is nothing in it to decompile. The tool that added it padded __LINKEDIT's file
size to a whole page and put __OINK right after it, in file and in memory.

This does the same, with the segment's contents either rebuilt from source
(tools/oinkpack.py writes build/oink/oink.rebuilt.bin: SecuROM's loader and
bundle, see src/oink/) or copied from the user's own original (orig/ is never
committed). The
tool also pointed static initializers at the loader (the first entry of
__mod_init_func); those entries are copied the same way, moved with the
segment.

Usage: python -I tools/addoink.py <linked PREY> <original PREY_i386> [segment contents]
"""
import struct
import sys

LC_SEGMENT = 1
PAGE = 0x1000


def segments(d):
    ncmds, sizeofcmds = struct.unpack_from("<2I", d, 16)
    off, out = 28, []
    for i in range(ncmds):
        cmd, size = struct.unpack_from("<2I", d, off)
        if cmd == LC_SEGMENT:
            out.append((i, off, size, d[off + 8:off + 24].rstrip(b"\0").decode()))
        off += size
    return ncmds, sizeofcmds, out


def main(argv):
    path, orig = argv[1:3]
    rebuilt = argv[3] if len(argv) > 3 else None
    d = bytearray(open(path, "rb").read())
    o = open(orig, "rb").read()
    _, _, osegs = segments(o)
    oink = [s for s in osegs if s[3] == "__OINK"]
    if not oink:
        sys.exit("addoink: no __OINK in %s" % orig)
    _, ooff, osize, _ = oink[0]
    cmd = bytearray(o[ooff:ooff + osize])
    _, _, ofileoff, ofilesize = struct.unpack_from("<4I", cmd, 24)
    data = o[ofileoff:ofileoff + ofilesize]
    if rebuilt:
        data = open(rebuilt, "rb").read()
        if len(data) != ofilesize:
            sys.exit("addoink: %s is not the segment's size" % rebuilt)

    ncmds, sizeofcmds, segs = segments(d)
    if any(s[3] == "__OINK" for s in segs):
        sys.exit("addoink: %s already has __OINK" % path)
    _, loff, lsize, _ = [s for s in segs if s[3] == "__LINKEDIT"][0]
    lvm, lvs, lfo, lfs = struct.unpack_from("<4I", d, loff + 24)
    # __LINKEDIT's file part padded to a page, as in the original
    end = lfo + lfs
    padded = (end + PAGE - 1) & ~(PAGE - 1)
    if len(d) != end:
        sys.exit("addoink: data after __LINKEDIT, not touching %s" % path)
    d += b"\0" * (padded - end)
    lfs = padded - lfo
    lvs = max(lvs, (lfs + PAGE - 1) & ~(PAGE - 1))
    struct.pack_into("<4I", d, loff + 24, lvm, lvs, lfo, lfs)
    # __OINK right after __LINKEDIT, in memory and in the file
    struct.pack_into("<4I", cmd, 24, lvm + lvs,
                     struct.unpack_from("<I", cmd, 28)[0], len(d), ofilesize)
    # insert the load command after __LINKEDIT's; the space before the first
    # section is padding, so nothing after the commands moves
    at = loff + lsize
    first = min(struct.unpack_from("<I", d, s[1] + 56 + k * 68 + 40)[0]
                for s in segs
                for k in range(struct.unpack_from("<I", d, s[1] + 48)[0])
                if struct.unpack_from("<I", d, s[1] + 56 + k * 68 + 40)[0])
    if 28 + sizeofcmds + len(cmd) > first:
        sys.exit("addoink: no room for another load command")
    tail = bytes(d[at:28 + sizeofcmds])
    d[at:at + len(cmd)] = cmd
    d[at + len(cmd):at + len(cmd) + len(tail)] = tail
    struct.pack_into("<2I", d, 16, ncmds + 1, sizeofcmds + len(cmd))
    d += data
    # initializer entries the tool pointed into __OINK
    ovm, ovs = struct.unpack_from("<2I", o, ooff + 24)
    nvm = struct.unpack_from("<I", cmd, 24)[0]
    def mod_init(buf):
        n, off = struct.unpack_from("<I", buf, 16)[0], 28
        for _ in range(n):
            c, size = struct.unpack_from("<2I", buf, off)
            if c == LC_SEGMENT:
                for k in range(struct.unpack_from("<I", buf, off + 48)[0]):
                    so = off + 56 + 68 * k
                    if buf[so:so + 16].rstrip(b"\0") == b"__mod_init_func":
                        return struct.unpack_from("<I", buf, so + 40)[0], struct.unpack_from("<I", buf, so + 36)[0]
            off += size
        return None, 0
    oo, osz = mod_init(o)
    no, nsz = mod_init(d)
    hooked = 0
    if oo is not None and no is not None and osz == nsz:
        for k in range(0, osz, 4):
            v = struct.unpack_from("<I", o, oo + k)[0]
            if ovm <= v < ovm + ovs:
                struct.pack_into("<I", d, no + k, v - ovm + nvm)
                hooked += 1
    open(path, "wb").write(d)
    print("addoink: __OINK %d bytes at file offset 0x%x, %d initializer hook(s)"
          % (len(data), len(d) - len(data), hooked))


if __name__ == "__main__":
    main(sys.argv)
