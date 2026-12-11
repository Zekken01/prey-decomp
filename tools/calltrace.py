"""Diff the sequence of calls and struct-field reads of one function, ours vs original.

Usage: python -I tools/calltrace.py <our.o> <orig binary> <symbol>

Each line is a call (virtual slot, or direct callee) or a field read 0xNN(%reg) with
NN >= 8; registers are dropped so that register-allocation noise does not show.
Useful for serialization functions, where the order of fields is the content.
"""
import difflib, re, subprocess, sys

def dis(path, sym):
    out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--disassemble-symbols=" + sym, path],
                         capture_output=True, text=True).stdout
    return out

def trace(text):
    seq = []
    for line in text.splitlines():
        m = re.search(r"\t(\w+)\s+(.*)$", line)
        if not m:
            continue
        op, args = m.group(1), m.group(2)
        if op.startswith("call"):
            v = re.match(r"\*(0x[0-9a-f]+)\(%e\w\w\)", args)
            if v:
                seq.append("vcall " + v.group(1))
            else:
                n = re.search(r"<([^>+]+)", args)
                seq.append("call")
        elif op.startswith("mov") or op.startswith("cmp") or op.startswith("lea"):
            for f in re.findall(r"(0x[0-9a-f]+)\(%e(?:si|di|bx|bp)\)", args):
                if int(f, 16) >= 8:
                    seq.append(op[:3] + " field " + f)
    return seq

if __name__ == "__main__":
    ours = trace(dis(sys.argv[1], sys.argv[3]))
    orig = trace(dis(sys.argv[2], sys.argv[3]))
    for l in difflib.unified_diff(orig, ours, "original", "ours", n=2, lineterm=""):
        print(l)
