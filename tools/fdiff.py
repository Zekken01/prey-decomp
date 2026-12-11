"""Show one function side by side: original binary vs compiled object.

Usage: python tools/fdiff.py <ours.o> <original binary> <mangled symbol>
Disassembles both with llvm-objdump (raw bytes shown) and prints a unified diff.
"""
import difflib
import re
import subprocess
import sys


def dis(path, sym):
    p = subprocess.run(["llvm-objdump", "-d", "--disassemble-symbols=" + sym, path], capture_output=True, text=True)
    lines = []
    started = False
    for ln in p.stdout.splitlines():
        if ln.endswith(">:"):
            started = True
            continue
        if not started or not ln.strip():
            continue
        m = re.match(r"\s*[0-9a-f]+:\s+((?:[0-9a-f]{2} )+)\s*(.*)", ln)
        if m:
            ins = re.sub(r"\s*<.*>$", "", m.group(2))
            ins = re.sub(r"\s+", " ", ins)
            lines.append(f"{m.group(1).strip():<24} {ins}")
    return lines


def main(ours, orig, sym):
    a = dis(orig, sym)
    b = dis(ours, sym)
    for ln in difflib.unified_diff(a, b, "original", "ours", n=3, lineterm=""):
        print(ln)


if __name__ == "__main__":
    main(*sys.argv[1:4])
