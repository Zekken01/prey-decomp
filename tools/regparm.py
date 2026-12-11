"""Find functions whose calling convention differs between the original and our build.

GCC 4.0 at -O3 (unit-at-a-time) passes arguments in %eax/%edx/%ecx to static
functions whose callers are all known. A function that reads one of those
registers before writing it was compiled as such a local function, so it was
static in the original source. This tool compares that property between the
original binary and our objects, which points at functions whose 'static'
keyword differs.

Usage: python -I tools/regparm.py <orig binary> <objdir> [<list.txt>]
  list.txt: the check.py --list output, to limit the scan to compiled symbols
"""
import os
import re
import subprocess
import sys

REGS = ("eax", "ecx", "edx")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+(\S+)\s*(.*)$")
FUNC = re.compile(r"^([0-9a-f]+) <(.+)>:$")


def reads_reg_args(lines):
    """True if the function reads %eax/%ecx/%edx before writing it."""
    written = set()
    for mnem, ops in lines[:40]:
        if mnem.startswith("call") or mnem.startswith("j") or mnem.startswith("ret"):
            break
        ops = ops.split("#")[0].strip()
        parts = [p.strip() for p in re.split(r",(?![^(]*\))", ops)] if ops else []
        if not parts:
            continue
        srcs, dst = parts[:-1], parts[-1]
        # two-operand forms read the destination too, except plain moves and lea
        reads = list(srcs)
        if not (mnem.startswith("mov") or mnem.startswith("lea") or mnem.startswith("pop")
                or mnem.startswith("set") or mnem.startswith("cvt")):
            reads.append(dst)
        if mnem.startswith("xor") and len(parts) == 2 and parts[0] == parts[1]:
            reads = []
        for r in REGS:
            if r in written:
                continue
            if any(("%" + r) in x for x in reads):
                return True
        for r in REGS:
            if ("%" + r) == dst or (len(parts) == 1 and ("%" + r) == parts[0] and mnem.startswith("pop")):
                written.add(r)
        if mnem.startswith("cltd"):
            written.add("edx")
    return False


def functions(path):
    out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--no-leading-addr", path],
                         capture_output=True, text=True, errors="replace").stdout
    funcs = {}
    cur = None
    for line in out.splitlines():
        m = re.match(r"^(?:[0-9a-f]+ )?<(.+)>:$", line.strip())
        if m:
            cur = m.group(1)
            funcs[cur] = []
            continue
        if cur is None:
            continue
        s = line.strip()
        if not s or s.endswith(":"):
            continue
        bits = s.split(None, 1)
        mnem = bits[0]
        ops = bits[1] if len(bits) > 1 else ""
        funcs[cur].append((mnem, ops))
    return funcs


def main():
    orig, objdir = sys.argv[1], sys.argv[2]
    ours = {}
    for root, _, files in os.walk(objdir):
        for f in files:
            if f.endswith(".o"):
                p = os.path.join(root, f)
                for name, lines in functions(p).items():
                    ours.setdefault(name, (p, lines))
    theirs = functions(orig)
    for name in sorted(ours):
        if name not in theirs or not name.startswith("__Z"):
            continue
        o = reads_reg_args(theirs[name])
        u = reads_reg_args(ours[name][1])
        if o != u:
            rel = os.path.relpath(ours[name][0], objdir)
            print("%-6s %-6s %s %s" % ("static" if o else "global", "static" if u else "global", rel, name))


if __name__ == "__main__":
    main()
