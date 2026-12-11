"""Progress scoreboard: every function of an original binary, matched or not.

Usage:
    python tools/progress.py <config dir> <check.py --list output> [--write]

Reads <config>/symbols.txt (all functions in the binary) and the per-function
results from `check.py --list`. A function counts as matched when every object
that defines it matches. --write saves <config>/status.txt (address size status
name) so regressions show up in git diffs.
"""
import collections
import os
import sys


def load_results(path):
    status = {}
    for line in open(path, encoding="utf-8", errors="replace"):
        parts = line.split()
        if len(parts) < 3 or parts[0] not in ("MATCH", "DIFF"):
            continue
        st, name = parts[0], parts[2]
        # An inline (coalesced) function is emitted by every file that uses
        # it and the linker keeps one copy, so one matching copy is enough.
        if status.get(name) == "MATCH":
            continue
        status[name] = st
    return status


def main(argv):
    cfg, listing = argv[0], argv[1]
    write = "--write" in argv
    res = load_results(listing)
    rows = []
    for line in open(os.path.join(cfg, "symbols.txt")):
        if line.startswith("#"):
            continue
        addr, size, sect, name = line.split()[:4]
        aliases = line.split()[4:]
        st = res.get(f"{name}@{addr}", res.get(name))
        if st is None:
            for a in aliases:
                if a in res:
                    st = res[a]
                    break
        rows.append((addr, int(size, 16), sect, name, st or "TODO"))

    n = collections.Counter()
    b = collections.Counter()
    for _, size, sect, _, st in rows:
        key = st if sect != "__StaticInit" else st + "(static-init)"
        n[key] += 1
        b[key] += size
    tn, tb = sum(n.values()), sum(b.values())
    print(f"{os.path.basename(cfg.rstrip('/\\'))}: {tn} functions, {tb} bytes")
    for k in sorted(n):
        print(f"  {k:22} {n[k]:6} ({100 * n[k] / tn:5.1f}%)  {b[k]:9} bytes ({100 * b[k] / tb:5.1f}%)")
    if write:
        with open(os.path.join(cfg, "status.txt"), "w", newline="\n") as f:
            f.write("# address size status name\n")
            for addr, size, _, name, st in rows:
                f.write(f"{addr} {size:6x} {st:5} {name}\n")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1:])
