"""Find functions whose only difference is the peephole2 scratch register.

GCC 4.0's i386 peephole "don't compare memory with zero" turns
`cmpl $0, MEM` into `movl MEM, %r; testl %r, %r`, taking %r from
peep2_find_free_register (recog.c). That function keeps a static
`search_ofs` which rotates through the registers and carries over from one
function to the next for the whole translation unit (it resets to 0 only
when no register is free). So one function with a different number of these
peepholes, or a function missing from the file, changes the scratch register
in every function compiled after it.

Usage:
  python tools/peep2.py <build dir> <original binary> <check list>
      Count DIFF functions that match once scratch registers are masked,
      grouped by object file.
  python tools/peep2.py --seq <object> <original binary>
      For one object, print each function's scratch-register sequence in
      ours and in the original, in address (compile) order, and mark the
      first function where they diverge.
"""
import collections
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

INS = re.compile(r"^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.*)$")


def dis(path, sym):
    p = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--disassemble-symbols=" + sym, path],
                       capture_output=True, text=True)
    out = []
    for line in p.stdout.splitlines():
        m = re.match(r"^\s*([0-9a-f]+):\s+(.*)$", line)
        if m:
            t = m.group(2).split("#")[0].split(";")[0].split("<")[0].strip()
            out.append(t)
    return out


LOAD = re.compile(r"^movl\s+(.+),\s*%(e[a-z]{2})$")


def scratch(ins):
    """Return list of (index, reg) for load+test pairs."""
    res = []
    for i in range(len(ins) - 1):
        m = LOAD.match(ins[i])
        if not m or m.group(1).startswith("%") or m.group(1).startswith("$"):
            continue
        r = m.group(2)
        if re.match(r"^testl\s+%" + r + r",\s*%" + r + "$", ins[i + 1]):
            res.append((i, r))
    return res


def mask(ins):
    ins = list(ins)
    for i, r in scratch(ins):
        ins[i] = ins[i].replace("%" + r, "%SCR")
        ins[i + 1] = "testl %SCR, %SCR"
    # addresses and branch targets
    return [re.sub(r"0x[0-9a-f]{4,}", "A", re.sub(r"^(j[a-z]+|calll|jmp)\s+\S+", r"\1 T", x)) for x in ins]


def classify(args):
    obj, orig, sym = args
    a, b = dis(orig, sym), dis(obj, sym)
    if len(a) != len(b):
        return sym, obj, "length"
    return sym, obj, "peep2" if mask(a) == mask(b) else "other"


def main_list(build, orig, listing):
    jobs = []
    for line in open(listing, encoding="utf-8", errors="replace"):
        f = line.split()
        if len(f) >= 3 and f[0] == "DIFF":
            obj = os.path.join(build, f[1].replace("\\", "/")[:-2] + ".o")
            jobs.append((obj, orig, f[2]))
    counts = collections.Counter()
    per = collections.Counter()
    dump = open(os.environ["PEEP2_DUMP"], "w") if os.environ.get("PEEP2_DUMP") else None
    with ThreadPoolExecutor(16) as ex:
        for sym, obj, k in ex.map(classify, jobs):
            counts[k] += 1
            if dump:
                dump.write(f"{k} {obj} {sym}\n")
            if k == "peep2":
                per[obj] += 1
    print(dict(counts))
    for obj, n in per.most_common(40):
        print(f"{n:5d} {obj}")


def main_seq(obj, orig):
    p = subprocess.run(["llvm-nm", "-n", obj], capture_output=True, text=True)
    syms = [l.split()[-1] for l in p.stdout.splitlines()
            if len(l.split()) == 3 and l.split()[1] in "TtSs" and not l.split()[-1].endswith(".eh")]
    for s in syms:
        a = [r for _, r in scratch(dis(orig, s))]
        b = [r for _, r in scratch(dis(obj, s))]
        if not a and not b:
            continue
        flag = "  " if a == b else "**"
        print(f"{flag} {s[:70]:70s} orig {' '.join(x[1:] for x in a)}")
        if a != b:
            print(f"   {'':70s} ours {' '.join(x[1:] for x in b)}")


if __name__ == "__main__":
    if sys.argv[1] == "--seq":
        main_seq(sys.argv[2], sys.argv[3])
    else:
        main_list(*sys.argv[1:4])
