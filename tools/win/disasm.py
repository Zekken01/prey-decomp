"""Disassemble the original with the names check.py found.

Usage: python tools/win/disasm.py <original> <report of check.py> <names file> <address> <bytes>

The names file has one "address name" per line (build/vars07.txt).
"""
import os, re, struct, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check


def main():
    img, at, size = check.Image(sys.argv[1]), int(sys.argv[4], 16), int(sys.argv[5])
    names = {}
    for l in open(sys.argv[3]):
        a, n = l.split(None, 1)
        names[int(a, 16)] = n.split("@", 1)[0] if n[0] not in "?_" else n.split()[0].rsplit("@", 1)[0]
    for l in open(sys.argv[2]):
        p = l.split(None, 4)
        if p[0] in ("MATCH", "ADDR") and p[1] != "-":
            names.setdefault(int(p[1], 16), p[4].split(" | ")[0].strip())
    raw = img.read(at, size)
    with tempfile.TemporaryDirectory() as d:
        s = os.path.join(d, "c.s")
        open(s, "w").write(".text\n" + "".join(".byte 0x%02x\n" % b for b in raw))
        subprocess.run(["clang", "-target", "i686-pc-windows-msvc", "-c", s, "-o", s + ".o"], check=True)
        out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--print-imm-hex", "--x86-asm-syntax=intel", s + ".o"], capture_output=True, text=True).stdout

    def say(v):
        if v in names:
            return names[v]
        for va, vs, name, _ in img.secs:
            if va <= v < va + vs and name in (".rdata", ".data"):
                b = img.read(v, min(60, va + vs - v)).split(b"\0")[0]
                if len(b) > 1 and all(32 <= c < 127 for c in b):
                    return '"%s"' % b.decode()
                b = img.read(v, 8) if v + 8 <= va + vs else bytes(8)
                return "%s float %g double %g" % (name, struct.unpack_from("<f", b)[0], struct.unpack("<d", b)[0])
    for l in out.splitlines():
        m = re.match(r"\s*([0-9a-f]+):\s*(.*)", l)
        if not m or m[2].strip() == "int3":
            continue
        t = re.sub(r" <[^>]*>", "", re.sub(r"\s+", " ", m[2]).strip())
        t = re.sub(r"^(call|j\w+) 0x([0-9a-f]+)$", lambda k: "%s 0x%x" % (k[1], at + int(k[2], 16) & 0xffffffff) if not 0 <= int(k[2], 16) < size else "%s @%s" % (k[1], k[2]), t)
        ann = [x for x in (say(int(v, 16)) for v in re.findall(r"0x([0-9a-f]{7,8})\b", t)) if x]
        print("%6x %s%s" % (int(m[1], 16), t, "  ; " + " ".join(ann) if ann else ""))


if __name__ == "__main__":
    main()
