"""Show one function side by side: original binary vs compiled object.

Usage: python tools/fdiff.py <ours.o> <original binary> <mangled symbol> [--raw] [-n CONTEXT]

Disassembles both with llvm-objdump and prints a unified diff. By default
link-time noise is hidden: branch and call targets inside the function become
offsets from its start, targets outside it become <ext>, and raw bytes are not
shown. --raw shows raw bytes and absolute targets.
"""
import difflib
import re
import subprocess
import sys


def dis(path, sym, raw):
    p = subprocess.run(["llvm-objdump", "-d", "--disassemble-symbols=" + sym, path],
                       capture_output=True, text=True)
    rows = []
    started = False
    for ln in p.stdout.splitlines():
        if ln.endswith(">:"):
            started = True
            continue
        if not started or not ln.strip():
            continue
        m = re.match(r"\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)", ln)
        if m:
            ins = re.sub(r"\s*<.*>$", "", m.group(3)).split("##")[0].strip()
            rows.append((int(m.group(1), 16), m.group(2).strip(), re.sub(r"\s+", " ", ins)))
    if not rows:
        return []
    start, end = rows[0][0], rows[-1][0] + 16
    out = []
    for addr, raw_bytes, ins in rows:
        if not raw:
            m = re.match(r"((?:j\w+|call\w*|loop\w*))\s+(0x[0-9a-f]+)$", ins)
            if m:
                t = int(m.group(2), 16)
                ins = f"{m.group(1)} " + (f"+{t - start:#x}" if start <= t < end else "<ext>")
            out.append(f"{addr - start:5x}  {ins}")
        else:
            out.append(f"{raw_bytes:<24} {ins}")
    return out


def main(argv):
    raw = "--raw" in argv
    ctx = 3
    if "-n" in argv:
        ctx = int(argv[argv.index("-n") + 1])
    args = [a for i, a in enumerate(argv) if a not in ("--raw", "-n") and (i == 0 or argv[i - 1] != "-n")]
    ours, orig, sym = args[:3]
    a = dis(orig, sym, raw)
    b = dis(ours, sym, raw)
    if not raw:
        # offsets differ once lengths diverge; compare on instruction text only
        a2 = [x[7:] for x in a]
        b2 = [x[7:] for x in b]
        sm = difflib.SequenceMatcher(None, a2, b2, autojunk=False)
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag == "equal":
                continue
            for k in range(max(0, i1 - ctx), i1):
                sys.stdout.write("  " + a[k] + "\n")
            for k in range(i1, i2):
                sys.stdout.write("- " + a[k] + "\n")
            for k in range(j1, j2):
                sys.stdout.write("+ " + b[k] + "\n")
            sys.stdout.write("  ...\n")
        return
    for ln in difflib.unified_diff(a, b, "original", "ours", n=ctx, lineterm=""):
        sys.stdout.write(ln + "\n")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    try:
        main(sys.argv[1:])
    except BrokenPipeError:
        pass
