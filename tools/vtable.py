"""Print a class's vtable from the Mac binary: python tools/vtable.py <binary> <Class>"""
import subprocess, struct, sys

def load(path):
    nm = subprocess.run(["llvm-nm", "-n", path], capture_output=True, text=True).stdout.split("\n")
    addr, byaddr = {}, {}
    for l in nm:
        p = l.split()
        if len(p) == 3:
            a = int(p[0], 16); addr[p[2]] = a; byaddr.setdefault(a, p[2])
    d = open(path, "rb").read()
    ncmds = struct.unpack_from("<I", d, 16)[0]; off = 28; segs = []
    for _ in range(ncmds):
        cmd, sz = struct.unpack_from("<II", d, off)
        if cmd == 1:
            vm, vs, fo, fs = struct.unpack_from("<IIII", d, off + 24); segs.append((vm, vs, fo))
        off += sz
    def rd(a):
        for vm, vs, fo in segs:
            if vm <= a < vm + vs:
                return struct.unpack_from("<I", d, fo + a - vm)[0]
    return addr, byaddr, rd

def main():
    path, cls = sys.argv[1], sys.argv[2]
    addr, byaddr, rd = load(path)
    v = addr["__ZTV%d%s" % (len(cls), cls)]
    end = min(a for a in byaddr if a > v)
    for i in range(2, (end - v) // 4):
        p = rd(v + 4 * i)
        if p is None:
            break
        name = byaddr.get(p, hex(p))
        print("0x%03x %s" % ((i - 2) * 4, subprocess.run(["llvm-cxxfilt", name], capture_output=True, text=True).stdout.strip()))

if __name__ == "__main__":
    main()
