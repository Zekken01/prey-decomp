"""fdis.py <binary> <symbol> -- one function's instructions, with string and
pointer-slot immediates annotated. Read-only helper for writing code from the binary."""
import re, subprocess, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO
binp, sym = sys.argv[1], sys.argv[2]
m = MachO(binp)
stubs = {}
ind = subprocess.run(["llvm-objdump", "--macho", "--indirect-symbols", binp], capture_output=True, text=True).stdout
for ln in ind.splitlines():
    mm = re.match(r"^0x([0-9a-f]+)\s+\d+\s+(\S+)", ln)
    if mm:
        stubs[int(mm.group(1), 16)] = mm.group(2)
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
    cm = re.search(r"call[l]?\s+0x([0-9a-f]+) <___dso_handle", l)
    if cm and int(cm.group(1), 16) in stubs:
        l = re.sub(r"<___dso_handle[^>]*>", "<" + stubs[int(cm.group(1), 16)] + ">", l)
    for a in re.findall(r"0x(27ed[0-9a-f]{3})\b", l):
        if int(a, 16) in stubs and "call" not in l:
            note.append("&" + stubs[int(a, 16)])
    for a in re.findall(r"\$0x([0-9a-f]{6})", l):
        s = strat(int(a, 16))
        if s: note.append(repr(s))
    print(l + ("   ; " + " ".join(note) if note else ""))
