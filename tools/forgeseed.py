"""Find a -frandom-seed string that gives a wanted GCC 4.0 crc32_string value.

GCC 4.0 names a file's static initialiser __GLOBAL__I_<path>_<crc(weak
name)>_<crc(random seed)> when the file exports nothing. Without
-frandom-seed the seed is random, so the original build's second hash can
only be reproduced by a seed with the same crc32_string value. CRC is affine
over GF(2), so a seed of characters '@'..'O' (0x40 | 4 free bits each) is
found by solving a linear system.

Usage: python tools/forgeseed.py <hex value> [prefix]
"""
import sys


def crc32_string(chk, s):
    """tree.c crc32_string: MSB first, polynomial 0x04c11db7, includes the NUL."""
    for ch in s + b"\0":
        v = ch << 24
        for _ in range(8):
            fb = 0x04C11DB7 if (v ^ chk) & 0x80000000 else 0
            chk = ((chk << 1) ^ fb) & 0xFFFFFFFF
            v = (v << 1) & 0xFFFFFFFF
    return chk


def forge(target, prefix=b"prey", nchars=10):
    def seed(bits):
        return prefix + bytes(0x40 | ((bits >> (4 * i)) & 0xF) for i in range(nchars))
    base = crc32_string(0, seed(0))
    cols = [crc32_string(0, seed(1 << k)) ^ base for k in range(4 * nchars)]
    # Gaussian elimination: find bits x with XOR of chosen cols == target ^ base.
    rows = []            # (pivot vector, combination of columns)
    for k, c in enumerate(cols):
        comb = 1 << k
        for v, cb in rows:
            if c ^ v < c:
                c ^= v
                comb ^= cb
        if c:
            rows.append((c, comb))
            rows.sort(reverse=True)
    want, comb = target ^ base, 0
    for v, cb in rows:
        if want ^ v < want:
            want ^= v
            comb ^= cb
    if want:
        raise ValueError("no solution")
    s = seed(comb)
    assert crc32_string(0, s) == target
    return s.decode()


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    pre = sys.argv[2].encode() if len(sys.argv) == 3 else b"prey"
    print(forge(int(sys.argv[1], 16), pre))
