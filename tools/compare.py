"""Compare functions in a compiled object with the same functions in an original binary.

Usage:
    python tools/compare.py <ours.o> <original binary> [symbol ...] [-v]

For every function symbol in the object's code sections that also exists in
the original, the bytes are compared after:
  - masking every byte the object's relocations will patch (call targets,
    absolute and PIC-relative addresses), in both copies;
  - dropping trailing alignment padding (NOP fill) at the end of each function.
Prints MATCH / DIFF per function and a summary. -v shows the first differing
offset for each DIFF.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO, relocations  # noqa: E402

CODE = ("__text", "__textcoal_nt", "__StaticInit")

# NOP fill sequences an assembler may use for `.align n,0x90` (longest first)
NOPS = [
    bytes.fromhex("8dbc2700000000"), bytes.fromhex("8db42600000000"), bytes.fromhex("8db600000000"),
    bytes.fromhex("8dbf00000000"), bytes.fromhex("8d742600"), bytes.fromhex("8d7600"),
    bytes.fromhex("89f6"), bytes.fromhex("8d3f"), bytes.fromhex("90"),
    bytes.fromhex("0f1f8400000000"), bytes.fromhex("0f1f800000000000"), bytes.fromhex("0f1f440000"),
    bytes.fromhex("0f1f4000"), bytes.fromhex("0f1f00"), bytes.fromhex("6690"),
    bytes.fromhex("660f1f440000"), bytes.fromhex("662e0f1f840000000000"),
]


def strip_padding(b, mask):
    """Remove trailing NOP fill; returns new length."""
    n = len(b)
    changed = True
    while changed and n:
        changed = False
        for nop in NOPS:
            if n >= len(nop) and b[n - len(nop):n] == nop and not any(mask[n - len(nop):n]):
                n -= len(nop)
                changed = True
                break
    return n


def object_functions(o):
    """(name, section, start, end) for each defined symbol in the object's code sections."""
    out = []
    for sect in o.sections:
        if sect.sectname not in CODE:
            continue
        syms = sorted({(s.value, s.name) for s in o.symbols
                       if s.defined and s.sect == sect.index and not s.name.endswith(".eh")
                       and not s.name.startswith("L")})
        addrs = sorted({v for v, _ in syms})
        for v, name in syms:
            i = addrs.index(v)
            end = addrs[i + 1] if i + 1 < len(addrs) else sect.addr + sect.size
            out.append((name, sect, v, end))
    return out


def main(argv):
    verbose = "-v" in argv
    args = [a for a in argv if a != "-v"]
    obj, orig = args[0], args[1]
    wanted = set(args[2:])
    o = MachO(obj)
    b = MachO(orig)
    orig_syms = {}
    for s in b.symbols:
        if s.defined and not s.name.endswith(".eh"):
            orig_syms.setdefault(s.name, s.value)
    orig_funcs = {}
    for name in CODE:
        for f in b.functions(name):
            orig_funcs[f.addr] = f

    results = []
    for name, sect, start, end in object_functions(o):
        if wanted and name not in wanted:
            continue
        if name not in orig_syms or orig_syms[name] not in orig_funcs:
            results.append((name, "MISSING", ""))
            continue
        of = orig_funcs[orig_syms[name]]
        ours = bytearray(o.data[sect.offset + (start - sect.addr):sect.offset + (end - sect.addr)])
        mask = bytearray(len(ours))
        for r in relocations(o, sect):
            a = r.address - (start - sect.addr)
            if 0 <= a < len(ours):
                for k in range(r.length):
                    if a + k < len(mask):
                        mask[a + k] = 1
        n = strip_padding(ours, mask)
        theirs = bytearray(b.read(of.addr, of.size))
        tm = bytearray(len(theirs))
        tm[:n] = mask[:n]
        tn = strip_padding(theirs, tm)
        if n != tn:
            results.append((name, "DIFF", f"length ours {n:#x} original {tn:#x}"))
            continue
        bad = [i for i in range(n) if not mask[i] and ours[i] != theirs[i]]
        if bad:
            results.append((name, "DIFF", f"first byte diff at +{bad[0]:#x} ({len(bad)} bytes)"))
        else:
            results.append((name, "MATCH", f"{n:#x} bytes"))

    for name, status, info in results:
        if status != "MATCH" or verbose:
            print(f"{status:7} {name} {info if verbose or status != 'MISSING' else ''}")
    m = sum(1 for r in results if r[1] == "MATCH")
    d = sum(1 for r in results if r[1] == "DIFF")
    x = sum(1 for r in results if r[1] == "MISSING")
    print(f"== {os.path.basename(obj)}: {m} match, {d} differ, {x} not in original")
    return results


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1:])
