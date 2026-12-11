"""Resolve non-lazy pointer slots in the Mac binary to the symbols they point at.
Usage: python tools/ptr.py <binary> 0xADDR [0xADDR ...]"""
import subprocess, sys
sys.path.insert(0, __file__.rsplit("\\", 1)[0].rsplit("/", 1)[0])
from vtable import load

def main():
    addr, byaddr, rd = load(sys.argv[1])
    syms = sorted(byaddr.items())
    import bisect
    keys = [a for a, _ in syms]
    for a in sys.argv[2:]:
        p = rd(int(a, 16))
        i = bisect.bisect_right(keys, p) - 1
        base, name = syms[i]
        dem = subprocess.run(["llvm-cxxfilt", name], capture_output=True, text=True).stdout.strip()
        print("%s -> 0x%x %s%s" % (a, p, dem, "" if p == base else "+0x%x" % (p - base)))

if __name__ == "__main__":
    main()
