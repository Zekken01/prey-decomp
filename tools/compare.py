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
import re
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


def forgive_local_calls(bad, ours, theirs, n, ostart, tstart, ours_at, orig_at):
    """A call to a function in the same section has no relocation, so its
    rel32 depends on how long the functions between are. Accept it when both
    sides call a function of the same name."""
    import struct
    left = set(bad)
    for i in sorted(bad):
        if i not in left:
            continue
        for p in range(max(0, i - 4), i):
            if p + 5 > n or ours[p] != 0xE8 or theirs[p] != 0xE8:
                continue
            if any(q in left for q in range(p, p + 1)):
                continue
            do = struct.unpack("<i", bytes(ours[p + 1:p + 5]))[0]
            dt = struct.unpack("<i", bytes(theirs[p + 1:p + 5]))[0]
            to = ostart + p + 5 + do
            tt = tstart + p + 5 + dt
            no, nt = ours_at.get(to), orig_at.get(tt)
            if no and no == nt:
                for q in range(p + 1, p + 5):
                    left.discard(q)
                break
    return sorted(left)


LITERAL = {"__cstring": None, "__literal4": 4, "__literal8": 8}


def _lit(m, addr):
    """(kind, bytes) of the literal at addr, or None."""
    for s_ in m.sections:
        if s_.sectname in LITERAL and s_.addr <= addr < s_.end and s_.offset:
            k = LITERAL[s_.sectname]
            if k is None:
                raw = m.data[s_.offset + addr - s_.addr:s_.offset + s_.size]
                return ("str", raw.split(b"\0", 1)[0])
            return ("lit", m.data[s_.offset + addr - s_.addr:s_.offset + addr - s_.addr + k])
    return None


def data_diff(o, b, sect, start, oaddr, n):
    """Compare the string and float literals a function refers to. Absolute
    references (non-PIC) read the address in place; PIC references are
    SECTDIFF pairs (literal - picbase), resolved through the pic base's
    offset in the function. Returns a description or None."""
    import struct
    rs = relocations(o, sect)
    base = start - sect.addr
    k = 0
    while k < len(rs):
        r = rs[k]
        k += 1
        if r.scattered and r.type in (2, 4) and k < len(rs) and rs[k].type == 1:
            pair = rs[k]
            k += 1
            a = r.address - base
            if not 0 <= a <= n - 4 or r.length != 4:
                continue
            if _lit(o, r.value) is None:
                continue
            disp = struct.unpack("<i", o.data[sect.offset + r.address:sect.offset + r.address + 4])[0]
            lo = _lit(o, pair.value + disp)   # disp = literal (+ addend) - pic base
            if lo is None:
                continue
            pb = oaddr + (pair.value - start)
            tdisp = struct.unpack("<i", bytes(b.read(oaddr + a, 4)))[0]
            lt = _lit(b, pb + tdisp)
        elif not r.pcrel and r.length == 4 and not r.extern and not r.scattered:
            a = r.address - base
            if not 0 <= a <= n - 4:
                continue
            ov = struct.unpack("<I", o.data[sect.offset + r.address:sect.offset + r.address + 4])[0]
            lo = _lit(o, ov)
            if lo is None:
                continue
            tv = struct.unpack("<I", bytes(b.read(oaddr + a, 4)))[0]
            lt = _lit(b, tv)
        else:
            continue
        if lt != lo:
            return f"at +{a:#x}: ours {lo[1][:40]!r} original {lt[1][:40] if lt else None!r}"
    return None


def _orig_index(b):
    """Name -> addresses and address -> function of the original, built once
    per MachO and kept on it, so callers comparing many objects (relink.py)
    do not rebuild them."""
    if not hasattr(b, "_cmp_index"):
        cands = {}
        for s in b.symbols:
            if s.defined and not s.name.endswith(".eh"):
                cands.setdefault(s.name, set()).add(s.value)
        orig_funcs = {}
        for name in CODE:
            for f in b.functions(name):
                orig_funcs[f.addr] = f
        orig_at = {}
        for s_ in b.symbols:
            if s_.defined and s_.value in orig_funcs:
                orig_at.setdefault(s_.value, s_.name)
        b._cmp_index = (cands, orig_funcs, orig_at)
    return b._cmp_index


def analyse(obj, b, wanted=(), check_data=True):
    """Pair each function of object `obj` with the original MachO `b` and
    compare. Returns (o, locate, rows); each row is a dict with name, sect,
    start, end, n (length without padding), addr (original address or
    None), status (MATCH / DIFF / MISSING) and info."""
    o = MachO(obj)
    wanted = set(wanted)
    cands, orig_funcs, orig_at = _orig_index(b)
    cands = dict(cands)

    funcs = object_functions(o)
    renamed = {}
    global_i = [n for n, _, _, _ in funcs if n.startswith("__GLOBAL__I_")]
    # A file with no named globals gets __GLOBAL__I_<input path>_<crc>_<random>.
    # The original was built from another path with another random seed, so
    # pair those names on "<file>.cpp_<crc>" alone.
    for gname in global_i:
        if gname in cands:
            continue
        mm = re.search(r"\.cpp_([0-9A-F]{8})_[0-9A-F]{8}$", gname)
        if not mm:
            continue
        stem = os.path.splitext(os.path.basename(obj))[0]
        tail = stem + ".cpp_" + mm.group(1)
        names = [n for n in cands if n.startswith("__GLOBAL__I_") and re.search(r"_" + re.escape(tail) + r"_[0-9A-F]{8}$", n)]
        if len(names) == 1 and len(cands[names[0]]) == 1:
            cands[gname] = cands[names[0]]
            renamed[gname] = names[0]
    # anchors: our symbols whose name occurs exactly once in the original
    anchors = {}
    for name, sect, start, end in funcs:
        c = cands.get(name)
        if c and len(c) == 1:
            anchors.setdefault(sect.index, []).append((start, next(iter(c))))

    def locate(name, sect, start):
        """Original address of `name`. Local names repeated across files
        (static initialisers, ___tcf_N, file-static helpers) are resolved by
        the offset from the nearest unique symbol in the same section."""
        c = cands.get(name)
        if not c:
            return None
        if len(c) == 1:
            return next(iter(c))
        if name.startswith("__Z41__static_initialization_and_destruction_0"):
            # the original puts each file's static initialiser right before
            # its __GLOBAL__I_<first global>; pair through that symbol
            for gname in global_i:
                g = cands.get(gname)
                if g and len(g) == 1:
                    gaddr = next(iter(g))
                    before = [v for v in c if v < gaddr]
                    if before:
                        return max(before)
        al = anchors.get(sect.index)
        if not al:
            return None
        a_ours, a_orig = min(al, key=lambda t: abs(t[0] - start))
        guess = a_orig + (start - a_ours)
        return min(c, key=lambda v: abs(v - guess))

    # function start -> name, both sides, for calls without relocations
    ours_at = {}
    for name, sect, fstart, fend in funcs:
        ours_at[(sect.index, fstart)] = name
    ours_at = {k[1]: v for k, v in ours_at.items()}
    rows = []
    for name, sect, start, end in funcs:
        if wanted and name not in wanted:
            continue
        row = dict(name=name, sym=name, sect=sect, start=start, end=end, n=0, addr=None)
        rows.append(row)
        addr = locate(name, sect, start)
        if addr is None or addr not in orig_funcs:
            row.update(status="MISSING", info="")
            continue
        row["addr"] = addr
        if len(cands[name]) > 1:
            name = f"{name}@{addr:08x}"
        name = renamed.get(name, name)
        row["name"] = name
        of = orig_funcs[addr]
        ours = bytearray(o.data[sect.offset + (start - sect.addr):sect.offset + (end - sect.addr)])
        mask = bytearray(len(ours))
        for r in relocations(o, sect):
            a = r.address - (start - sect.addr)
            if 0 <= a < len(ours):
                for k in range(r.length):
                    if a + k < len(mask):
                        mask[a + k] = 1
        n = strip_padding(ours, mask)
        row["n"] = n
        theirs = bytearray(b.read(of.addr, of.size))
        tm = bytearray(len(theirs))
        tm[:n] = mask[:n]
        tn = strip_padding(theirs, tm)
        if n != tn:
            row.update(status="DIFF", info=f"length ours {n:#x} original {tn:#x}")
            continue
        bad = [i for i in range(n) if not mask[i] and ours[i] != theirs[i]]
        if bad:
            bad = forgive_local_calls(bad, ours, theirs, n, start, of.addr, ours_at, orig_at)
        if bad:
            row.update(status="DIFF", info=f"first byte diff at +{bad[0]:#x} ({len(bad)} bytes)")
        else:
            dd = data_diff(o, b, sect, start, of.addr, n) if check_data else None
            if dd:
                row.update(status="DIFF", info="data " + dd)
            else:
                row.update(status="MATCH", info=f"{n:#x} bytes")
    return o, locate, rows


def main(argv, b=None):
    verbose = "-v" in argv
    check_data = os.environ.get("CHECK_DATA", "1") != "0"
    args = [a for a in argv if a not in ("-v", "-d")]
    obj, orig = args[0], args[1]
    if b is None:
        b = MachO(orig)
    _o, _locate, rows = analyse(obj, b, args[2:], check_data)
    results = [(r["name"], r["status"], r["info"]) for r in rows]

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
