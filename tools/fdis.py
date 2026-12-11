"""fdis.py <binary> <symbol> -- one function's instructions, with string and
pointer-slot immediates annotated. Read-only helper for writing code from the binary."""
import re, subprocess, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO
binp, sym = sys.argv[1], sys.argv[2]
m = MachO(binp)
import struct
def stub_map(m):
    """address of each __jump_table / __pointers slot -> symbol name, from the
    sections' reserved1 and LC_DYSYMTAB's indirect symbol table. (llvm-objdump
    pairs these wrongly for objects with both sections.)"""
    d = m.data
    ncmds = struct.unpack("<I", d[16:20])[0]
    p, sects, indoff = 28, [], None
    for _ in range(ncmds):
        cmd, csz = struct.unpack("<II", d[p:p + 8])
        if cmd == 0x1:
            nsects = struct.unpack("<I", d[p + 48:p + 52])[0]
            for k in range(nsects):
                q = p + 56 + k * 68
                name = d[q:q + 16].rstrip(b"\0").decode()
                addr, size = struct.unpack("<II", d[q + 32:q + 40])
                flags, r1, r2 = struct.unpack("<III", d[q + 56:q + 68])
                sects.append((name, addr, size, flags & 0xff, r1, r2))
        elif cmd == 0xb:
            indoff, nind = struct.unpack("<II", d[p + 56:p + 64])
        p += csz
    res = {}
    if indoff is None:
        return res
    for name, addr, size, typ, r1, r2 in sects:
        if typ == 8:      # S_SYMBOL_STUBS
            step = r2
        elif typ in (6, 7):   # non-lazy / lazy pointers
            step = 4
        else:
            continue
        for k in range(size // step):
            idx = struct.unpack("<I", d[indoff + 4 * (r1 + k):indoff + 4 * (r1 + k) + 4])[0]
            if idx & 0xc0000000:
                continue
            res[addr + k * step] = m.symbols[idx].name
    return res
stubs = stub_map(m)
out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--disassemble-symbols=" + sym, binp],
                     capture_output=True, text=True).stdout.splitlines()[6:]
def strat(a):
    try:
        b = m.read(a, 48).split(b"\0")[0]
    except Exception:
        return None
    if len(b) >= 2 and all(32 <= c < 127 or c in (9, 10) for c in b):
        return b.decode()
    return None
for l in out:
    l = re.sub(r"^ *([0-9a-f]+):\s*", r"\1 ", l)
    l = re.sub(r"<" + re.escape(sym) + r"\+0x([0-9a-f]+)>", r"<+\1>", l)
    if " nop" in l and len(l.split()) <= 2:
        continue
    note = []
    cm = re.search(r"call[l]?\s+0x([0-9a-f]+)( <[^>]*>)?", l)
    if cm and int(cm.group(1), 16) in stubs:
        # a dyld stub: in the binary it shows as ___dso_handle, in an object as an offset
        l = l[:cm.start()] + "calll 0x%s <%s>" % (cm.group(1), stubs[int(cm.group(1), 16)]) + l[cm.end():]
    for a in re.findall(r"0x(27ed[0-9a-f]{3})\b", l):
        if int(a, 16) in stubs and "call" not in l:
            note.append("&" + stubs[int(a, 16)])
    for a in re.findall(r"\$0x([0-9a-f]{6})", l):
        s = strat(int(a, 16))
        if s: note.append(repr(s))
    print(l + ("   ; " + " ".join(note) if note else ""))
