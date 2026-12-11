"""Disassemble a game.so function and annotate %ebx-relative operands.

Usage: python -I tools/picdis.py <binary> <symbol>
The PIC base is the address after the first call to ___i686.get_pc_thunk.bx.
Strings are shown quoted, pointer slots are resolved to symbol names.
"""
import re, subprocess, sys, struct
sys.path.insert(0, "tools")
from macho import MachO

def main(binp, sym):
    out = subprocess.run([sys.executable, "-I", "tools/fdis.py", binp, sym], capture_output=True, text=True).stdout
    m = MachO(binp)
    names = {}
    for line in subprocess.run(["llvm-nm", binp], capture_output=True, text=True).stdout.splitlines():
        p = line.split()
        if len(p) == 3:
            names[int(p[0], 16)] = p[2]
    base = None
    lines = out.splitlines()
    for i, l in enumerate(lines):
        if base is None and "get_pc_thunk.bx" in l and i + 1 < len(lines):
            base = int(lines[i + 1].split()[0], 16)
        note = ""
        mm = re.search(r"(-?0x[0-9a-f]+)\(%ebx\)", l)
        if base is not None and mm and "(%ebx," not in l:
            a = (base + int(mm.group(1), 16)) & 0xffffffff
            try:
                if l.split()[1].startswith("lea"):
                    if a in names:
                        note = names[a]
                    else:
                        s = m.read(a, 96).split(b"\0")[0]
                        note = repr(s.decode("latin1")) if s and all(32 <= c < 127 or c in (9, 10) for c in s) else hex(a)
                else:
                    t = struct.unpack("<I", m.read(a, 4))[0]
                    note = "&" + names.get(t, hex(t)) if t in names else names.get(a, hex(a))
            except Exception:
                note = hex(a)
        if l.rstrip().endswith("nop"):
            continue
        print(l + ("   ; " + note if note else ""))

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
