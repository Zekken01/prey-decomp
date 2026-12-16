"""Put the functions of one assembly file in the original binary's order.

A few objects still come out of GCC with two or three functions in a different
order from the original. The functions themselves match; the order comes from
ties in GCC 4.0's inliner that no source change found so far reproduces (see
README, "Matching notes"). For those objects, listed in
config/<cfg>/asmorder.txt, tools/link.sh runs this script on the assembly
before assembling the object it links. The scoreboard still compiles the
plain source, so these objects keep showing as out of order there.

Only whole function blocks move: in __TEXT,__text a block runs from the
`.align` line before a function's label to the next function's `.align`
(or the next section directive); the function's `.eh` record in
__TEXT,__eh_frame moves the same way. Blocks are put back into the same
slots, sorted by the function's address in the original, so all padding,
literals and other sections stay where GCC put them.

Usage: python -I tools/asmorder.py <in.s> <original binary> <out.s>
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO  # noqa: E402

SECTION = re.compile(r"^\s*\.(text|data|const|cstring|literal4|literal8|"
                     r"mod_init_func|mod_term_func|section|static_data|"
                     r"const_data|objc_\w+)\b(.*)$")
LABEL = re.compile(r"^([A-Za-z_.$][\w.$]*):\s*$")
NAMED = re.compile(r"^\s*\.(globl|private_extern|weak_definition)\s+(\S+)")


def section_of(m):
    kind, rest = m.group(1), m.group(2)
    if kind == "text":
        return "__text"
    if kind == "section":
        parts = [p.strip() for p in rest.split(",")]
        if len(parts) >= 2:
            return parts[1]
    return "." + kind


def reorder(lines, order):
    """Return lines with __text and __eh_frame function blocks sorted by order."""
    sect = None
    starts = []          # (index, section, symbol) of each block start
    breaks = set()       # indexes of section directives (end any open block)
    for i, line in enumerate(lines):
        m = SECTION.match(line)
        if m:
            sect = section_of(m)
            breaks.add(i)
            continue
        if sect == "__eh_frame":
            # an FDE starts at its `.globl X.eh` (or `X.eh:`) line; the
            # `.align 2` before it closes the previous FDE
            n = NAMED.match(line)
            lab = LABEL.match(line)
            name = n.group(2) if n and n.group(1) == "globl" else (lab.group(1) if lab else None)
            if name and name.endswith(".eh") and name[:-3] in order:
                if lab and i > 0 and NAMED.match(lines[i - 1]) and \
                        NAMED.match(lines[i - 1]).group(2) == name:
                    continue        # label right after its .globl: already started
                starts.append((i, sect, name[:-3]))
            continue
        if sect not in ("__text", "__textcoal_nt") or not line.lstrip().startswith(".align"):
            continue
        # the block is a function (or its .eh) if a label of a known symbol
        # follows within the next few directive lines
        for j in range(i + 1, min(i + 6, len(lines))):
            n = NAMED.match(lines[j])
            lab = LABEL.match(lines[j])
            name = n.group(2) if n else (lab.group(1) if lab else None)
            if name is None:
                continue
            base = name[:-3] if name.endswith(".eh") else name
            if base in order and (sect == "__eh_frame") == name.endswith(".eh"):
                starts.append((i, sect, base))
            break
    if not starts:
        return lines
    # each block ends at the next block start or section directive
    bounds = sorted(set([s[0] for s in starts]) | breaks | {len(lines)})
    blocks = []
    startset = {s[0] for s in starts}
    for i, sect, base in starts:
        end = bounds[bounds.index(i) + 1]
        # a jump table GCC put in .const partway through the function: the
        # body resumes in the same section afterwards, so the block goes on
        while end in breaks and end < len(lines):
            k = end + 1
            while k < len(lines) and not SECTION.match(lines[k]) and k not in startset:
                t = lines[k]
                lab = LABEL.match(t)
                if NAMED.match(t) or (lab and not lab.group(1).startswith("L")):
                    break
                k += 1
            m = SECTION.match(lines[k]) if k < len(lines) else None
            if k in startset or m is None or section_of(m) != sect or k == end:
                break
            end = bounds[bounds.index(k) + 1] if k in bounds else end
            if end <= k:
                break
        blocks.append((i, end, sect, base))
    # permute the blocks of each section across the whole file: each block
    # keeps a slot (GCC switches sections between functions for their
    # strings), and the slots take the functions in the original's order
    out = list(lines)
    for sect in sorted({b[2] for b in blocks}):
        slots = [b for b in blocks if b[2] == sect]
        want = sorted(slots, key=lambda b: order[b[3]])
        if want == slots:
            continue
        for slot, b in zip(slots, want):
            out[slot[0]:slot[1]] = [None] * (slot[1] - slot[0])
            out[slot[0]] = lines[b[0]:b[1]]
    flat = []
    for x in out:
        if x is None:
            continue
        if isinstance(x, list):
            flat.extend(x)
        else:
            flat.append(x)
    return flat


def main(argv):
    src, orig, dst = argv[1:4]
    m = MachO(orig)
    idx = [i + 1 for i, s in enumerate(m.sections)
           if s.segname == "__TEXT" and s.sectname in ("__text", "__textcoal_nt")]
    addrs = {}
    for s in m.symbols:
        if s.defined and s.sect in idx and not s.name.endswith(".eh"):
            addrs.setdefault(s.name, []).append(s.value)
    lines = open(src, encoding="latin1", newline="").read().split("\n")
    # names this file defines (function labels)
    mine = [LABEL.match(l).group(1) for l in lines if LABEL.match(l)]
    mine = [n for n in mine if n in addrs]
    # names defined once in the original fix the object's address range;
    # a static name defined in several objects (___tcf_0 ...) takes its
    # address from inside that range
    # the object occupies one contiguous run of the original's __text: from
    # its lowest uniquely named function, as many symbols as it defines
    if not [n for n in mine if len(addrs[n]) == 1]:
        mine = []
    lo = min([addrs[n][0] for n in mine if len(addrs[n]) == 1] or [0])
    every = sorted(a for v in addrs.values() for a in v)
    start = every.index(lo)
    first = min(start, *[every.index(addrs[n][0]) for n in mine if len(addrs[n]) == 1])
    span = every[first:first + len(set(mine))]
    hi = span[-1]
    order = {}
    for n in mine:
        inside = [a for a in addrs[n] if every[first] <= a <= hi]
        order[n] = min(inside) if inside else min(addrs[n])
    new = reorder(lines, order) if mine else list(lines)
    # stubs, non-lazy pointers and .lcomm statics in the original's order
    import asmfallback
    o = asmfallback.Original(orig)
    new = asmfallback.data_order(asmfallback.jumptable_order(asmfallback.literal_order(asmfallback.except_order(asmfallback.cstring_order(asmfallback.eh_order(asmfallback.indirect_order(asmfallback.lcomm_order(new, o), o), o), o), o), o), o), o)
    open(dst, "w", encoding="latin1", newline="").write("\n".join(new))
    moved = sum(1 for a, b in zip(lines, new) if a != b)
    print("asmorder: %s, %d lines moved" % (os.path.basename(src), moved))


if __name__ == "__main__":
    main(sys.argv)
