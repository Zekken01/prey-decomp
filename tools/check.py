"""Assemble compiler output and compare every function with an original binary.

Usage:
    python tools/check.py <dir of .s files> <original binary> [-v] [--list]

Assembles each .s with LLVM (clang --target=i386-apple-darwin8), then runs the
byte comparison from compare.py on each object. Prints per-file counts and a
total. --list prints every function's status.
"""
import concurrent.futures as cf
import io
import os
import re
import subprocess
import sys
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare  # noqa: E402
import asfix  # noqa: E402

CLANG = os.environ.get("CLANG", "clang")


ASFIX_TIME = os.path.getmtime(asfix.__file__)


def assemble(s_path):
    o_path = s_path[:-2] + ".o"
    if os.path.exists(o_path) and os.path.getmtime(o_path) >= max(os.path.getmtime(s_path), ASFIX_TIME):
        return o_path, ""
    src = s_path
    text = open(s_path, encoding="latin1").read()
    fixed = asfix.fix(text)
    if fixed != text:
        src = s_path[:-2] + ".fixed.s"
        open(src, "w", encoding="latin1", newline="\n").write(fixed)
    p = subprocess.run([CLANG, "--target=i386-apple-darwin8", "-w", "-c", src, "-o", o_path],
                       capture_output=True, text=True)
    if p.returncode:
        return None, p.stderr.strip().splitlines()[-1] if p.stderr.strip() else "assembler failed"
    return o_path, ""


def main(argv):
    verbose = "-v" in argv
    listing = "--list" in argv
    args = [a for a in argv if not a.startswith("-")]
    root, orig = args[0], args[1]
    # link/ holds the link step's objects, the assembly fallback among them
    files = sorted(os.path.join(dp, f) for dp, _, fs in os.walk(root) for f in fs
                   if f.endswith(".s") and not f.endswith(".fixed.s") and not f.startswith("_")
                   and os.sep + "link" not in dp and "/link" not in dp)
    # Score only the objects the module links. Experiments leave other assembly
    # next to them (the *.trace_p*.s files are compiled with a forced register
    # phase), and a match there says nothing about the source.
    order = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "config",
                         {"engine": "PREY"}.get(os.path.basename(os.path.normpath(root)),
                                                os.path.basename(os.path.normpath(root))),
                         "linkorder.txt")
    if os.path.exists(order):
        linked = {os.path.splitext(l.strip())[0].replace("\\", "/") for l in open(order) if l.strip()}
        files = [f for f in files
                 if os.path.splitext(os.path.relpath(f, root))[0].replace("\\", "/") in linked]
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        objs = list(ex.map(assemble, files))
    total = {"MATCH": 0, "DIFF": 0, "MISSING": 0}
    all_results = []
    for s_path, (o_path, err) in zip(files, objs):
        rel = os.path.relpath(s_path, root)
        if o_path is None:
            print(f"ASM-FAIL {rel}: {err}")
            continue
        buf = io.StringIO()
        with redirect_stdout(buf):
            res = compare.main([o_path, orig] + (["-v"] if verbose else []))
        c = {"MATCH": 0, "DIFF": 0, "MISSING": 0}
        for name, st, info in res:
            c[st] += 1
            total[st] += 1
            all_results.append((rel, name, st, info))
        print(f"{c['MATCH']:5} match {c['DIFF']:5} differ {c['MISSING']:4} missing  {rel}")
    if listing:
        for rel, name, st, info in all_results:
            print(f"{st:7} {rel} {name} {info}")
    n = total["MATCH"] + total["DIFF"]
    print(f"== per object (inline functions counted once per object): {total['MATCH']} match / {n} compared")
    # Unique by symbol: a symbol matches if every object that has it matches.
    status = {}
    for rel, name, st, info in all_results:
        if st == "MISSING":
            continue
        status[name] = "DIFF" if st == "DIFF" or status.get(name) == "DIFF" else "MATCH"
    um = sum(1 for v in status.values() if v == "MATCH")
    print(f"== unique functions: {um} match / {len(status)} compared ({100 * um / max(1, len(status)):.1f}%)")
    return all_results


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1:])
