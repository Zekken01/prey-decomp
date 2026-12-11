"""Delete build outputs (.s, .fixed.s, .o, .err) whose source is not in the build list.

Usage: python tools/clean_stale.py <build dir> <build_list.txt>
Stale objects from test compiles would otherwise be scored by check.py.
"""
import os
import sys


def main(root, listfile):
    want = set()
    for line in open(listfile):
        line = line.strip()
        if line:
            want.add(os.path.splitext(line)[0].replace("\\", "/"))
    removed = 0
    for dp, _, fs in os.walk(root):
        for f in fs:
            if f.startswith("_"):
                continue
            rel = os.path.relpath(os.path.join(dp, f), root).replace("\\", "/")
            for ext in (".fixed.s", ".s", ".o", ".err"):
                if rel.endswith(ext):
                    stem = rel[: -len(ext)]
                    break
            else:
                continue
            if stem not in want:
                os.remove(os.path.join(dp, f))
                removed += 1
    if removed:
        print(f"removed {removed} stale build files")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
