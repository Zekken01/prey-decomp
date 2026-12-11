"""Score source variants: compare several of our symbols against one original.

Usage: python tools/vdiff.py <ours.o> <original binary> <original symbol> <our symbol>...

For each of our symbols prints the number of differing instruction lines
against the original (same normalisation as fdiff.py, plus absolute
addresses in immediates and memory operands hidden). 0 means the variant
matches apart from relocations. Use it with temporary copies of a function
renamed _v1, _v2... in the source file.
"""
import difflib
import re
import sys

sys.path.insert(0, __import__("os").path.dirname(__file__))
from fdiff import dis  # noqa: E402


def norm(rows):
    out = []
    for r in rows:
        ins = r[-1] if isinstance(r, tuple) else r
        ins = re.sub(r"\$0x[0-9a-f]{4,}", "$ADDR", ins)
        ins = re.sub(r"(?<![\w$])0x[0-9a-f]{4,}(?=[,(]|$)", "ADDR", ins)
        out.append(ins)
    return out


def main():
    ours, orig, osym = sys.argv[1:4]
    ref = norm(dis(orig, osym, False))
    for sym in sys.argv[4:]:
        got = norm(dis(ours, sym, False))
        n = sum(1 for d in difflib.ndiff(ref, got) if d[:1] in "+-")
        print(f"{n:5d}  {sym}  ({len(got)} vs {len(ref)} insns)")


if __name__ == "__main__":
    main()
