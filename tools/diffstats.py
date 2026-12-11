"""Classify differing functions by kind of difference.

Usage: python tools/diffstats.py <build dir> <original binary> <check list> [--offsets N]

For every DIFF line in the `check.py --list` output, disassembles the function
in our object and in the original and puts it in one class:

  length      instruction count differs
  regalloc    same instructions, only register names differ
  offset      same instructions, only displacements/immediates differ
  mixed       same count, both kinds of difference, or opcode changes

For "offset" and "mixed" functions it also tallies (original, ours) pairs of
differing displacements. A pair that recurs across many functions is usually a
class-layout difference: one member too many or too few before that offset.
"""
import collections
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

INS = re.compile(r"\s*[0-9a-f]+:\s+(?:[0-9a-f]{2} )+\s*(.*)")
REG = re.compile(r"%[a-z0-9]+")
NUM = re.compile(r"-?0x[0-9a-f]+|\$-?\d+|\b\d+\b")


def dis(path, sym):
    p = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--disassemble-symbols=" + sym, path],
                       capture_output=True, text=True)
    out, started = [], False
    for ln in p.stdout.splitlines():
        if ln.endswith(">:"):
            started = True
            continue
        if started:
            m = re.match(r"\s*[0-9a-f]+:\s+(.*)", ln)
            if m:
                ins = re.sub(r"\s*<.*>$", "", m.group(1)).split("##")[0]
                out.append(re.sub(r"\s+", " ", ins).strip())
    # drop trailing alignment
    while out and out[-1] in ("nop", "xchgw %ax, %ax") or (out and out[-1].startswith("nop")):
        out.pop()
    return out


def is_branch(ins):
    return ins.startswith(("j", "call", "loop"))


def classify(item):
    obj, orig, sym = item
    a, b = dis(orig, sym), dis(obj, sym)
    if not a or not b:
        return sym, "missing", []
    if len(a) != len(b):
        return sym, "length", []
    reg = off = other = False
    pairs = []
    for x, y in zip(a, b):
        if x == y:
            continue
        if is_branch(x) and is_branch(y) and x.split()[0] == y.split()[0]:
            continue  # targets differ by link address only
        xo, yo = x.split(" ", 1)[0], y.split(" ", 1)[0]
        if xo != yo:
            other = True
            continue
        if REG.sub("R", x) == REG.sub("R", y):
            reg = True
            continue
        if NUM.sub("N", x) == NUM.sub("N", y):
            if "(%e" in x and "(%e" in y and "(%esp" not in x and "(%esp" not in y:
                nx, ny = NUM.findall(x), NUM.findall(y)
                for p, q in zip(nx, ny):
                    if p != q:
                        pairs.append((p, q))
            # PIC-relative and absolute addresses differ by link layout; not a source difference
            if REG.findall(x) and all(r in ("%ebx", "%ecx", "%eax", "%edx", "%esi", "%edi", "%ebp") for r in REG.findall(x)) and not pairs:
                pass
            off = True
            continue
        other = True
    if other or (reg and off):
        kind = "mixed"
    elif reg:
        kind = "regalloc"
    elif off:
        kind = "offset"
    else:
        kind = "linkonly"
    return sym, kind, pairs


def main(build, orig, listing, top=40):
    items = []
    for ln in open(listing, encoding="utf-8", errors="replace"):
        parts = ln.split()
        if len(parts) >= 3 and parts[0] == "DIFF":
            obj = os.path.join(build, parts[1].replace("\\", os.sep)[:-2] + ".o")
            items.append((obj, orig, parts[2]))
    seen, uniq = set(), []
    for it in items:
        if it[2] not in seen:
            seen.add(it[2])
            uniq.append(it)
    with ThreadPoolExecutor(max_workers=os.cpu_count()) as ex:
        res = list(ex.map(classify, uniq))
    kinds = collections.Counter(k for _, k, _ in res)
    print("kinds:", dict(kinds))
    pairs = collections.Counter()
    funcs = collections.defaultdict(set)
    for sym, _, ps in res:
        for p in set(ps):
            pairs[p] += 1
            funcs[p].add(sym)
    print(f"\nmost common displacement pairs (original -> ours), by functions affected:")
    for (p, q), n in pairs.most_common(top):
        ex = sorted(funcs[(p, q)])[0]
        print(f"  {n:4}  {p:>10} -> {q:<10}  e.g. {ex}")
    with open(os.path.join(build, "_kinds.txt"), "w") as f:
        for sym, k, _ in sorted(res, key=lambda r: (r[1], r[0])):
            f.write(f"{k:8} {sym}\n")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    top = int(sys.argv[sys.argv.index("--offsets") + 1]) if "--offsets" in sys.argv else 40
    main(sys.argv[1], sys.argv[2], sys.argv[3], top)
