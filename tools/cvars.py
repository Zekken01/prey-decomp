"""Recover idCVar definitions from an original binary's static initialisers.

Usage: python tools/cvars.py <original binary> [anchor-substring] [--all]

GCC inlines idCVar's constructor, so each static cvar is set up by a run of
stores into its fields:
    +0x00 vtable   +0x04 name    +0x08 value       +0x0c description
    +0x10 flags    +0x14 min     +0x18 max         +0x1c valueStrings
    +0x20 valueCompletion        +0x2c internalVar (= this)
This finds those stores in __StaticInit, groups them per translation unit
(by the __GLOBAL__I_ symbol that follows each initialiser), and prints C++
declarations in initialisation order, which is source order.

By default only cvars whose names are not in the Doom 3 GPL source are
printed with a "// not in Doom 3" mark; --all prints every one.
"""
import bisect
import os
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

FLAGS = ["CVAR_BOOL", "CVAR_INTEGER", "CVAR_FLOAT", "CVAR_SYSTEM", "CVAR_RENDERER", "CVAR_SOUND",
         "CVAR_GUI", "CVAR_GAME", "CVAR_TOOL", "CVAR_USERINFO", "CVAR_SERVERINFO", "CVAR_NETWORKSYNC",
         "CVAR_STATIC", "CVAR_CHEAT", "CVAR_NOCHEAT", "CVAR_INIT", "CVAR_ROM", "CVAR_ARCHIVE", "CVAR_MODIFIED"]


def cstr(m, a):
    if not a:
        return None
    try:
        b = m.read(a, 512).split(b"\0")[0]
    except KeyError:
        return "<0x%x>" % a  # not a string literal (computed default)
    return b.decode("latin1")


def quote(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\t", "\\t") + '"'


def flagstr(f):
    f &= ~(1 << 12)  # CVAR_STATIC is added by the constructor
    parts = [n for i, n in enumerate(FLAGS) if f & (1 << i)]
    rest = f & ~((1 << len(FLAGS)) - 1)
    if rest:
        parts.append(hex(rest))
    return " | ".join(parts) if parts else "0"


def fl(v):
    bits = v & 0xffffffff
    x = struct.unpack("<f", struct.pack("<I", bits))[0]
    for digits in range(1, 10):
        t = f"{x:.{digits}g}"
        if struct.unpack("<I", struct.pack("<f", float(t)))[0] == bits:
            break
    if "e" in t:
        t = repr(float(t))
    if "." not in t and "e" not in t:
        t += ".0"
    return t + "f"


def completion(name):
    """Source spelling of a valueCompletion function, e.g.
    idCmdSystem::ArgCompletion_Integer<0,3>."""
    if not name:
        return None
    p = subprocess.run(["llvm-cxxfilt", "-_"], input=name, capture_output=True, text=True)
    d = p.stdout.strip()
    d = re.sub(r"^void ", "", d)
    d = d[:d.index("(")] if "(" in d else d
    d = d.replace("&", "").replace(", ", ",")
    return d


def main(path, want=None, show_all=False):
    m = MachO(path)
    syms = sorted((s.value, s.name) for s in m.symbols if s.defined and not s.name.endswith(".eh"))
    addrs = [v for v, _ in syms]
    byaddr = {}
    for v, n in syms:
        byaddr.setdefault(v, n)

    def name_at(a):
        return byaddr.get(a)

    sect = next(s for s in m.sections if s.sectname == "__StaticInit")
    out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--section=__StaticInit", path],
                         capture_output=True, text=True).stdout.splitlines()
    anchors = sorted((v, n) for v, n in syms if n.startswith("__GLOBAL__I_") and sect.addr <= v < sect.addr + sect.size)
    anchor_addrs = [v for v, _ in anchors]

    fields = {}  # base -> {off: imm}
    order = []
    cur_ptr_reg = None
    regs = {}
    for ln in out:
        mm = re.match(r"\s*([0-9a-f]+):\s+(.*)", ln)
        if not mm:
            continue
        pc = int(mm.group(1), 16)
        ins = mm.group(2).split("##")[0].strip()
        # movl %eax, BASE  right after addl $0x8, %eax  -> vtable store
        m1 = re.match(r"movl\s+\$(0x[0-9a-f]+|\d+), (0x[0-9a-f]+)$", ins)
        m2 = re.match(r"movl\s+%e[a-d]x, (0x[0-9a-f]+)$", ins)
        if re.match(r"(call|j|ret)", ins):
            regs = {}
        if m2 and cur_ptr_reg:
            base = int(m2.group(1), 16)
            if base not in fields:
                fields[base] = {"pc": pc}
                order.append(base)
            cur_ptr_reg = None
            continue
        if re.match(r"addl\s+\$0x8, %e[a-d]x$", ins):
            cur_ptr_reg = True
            continue
        cur_ptr_reg = None if not ins.startswith("movl") else cur_ptr_reg
        # track simple register constants: xorl %r,%r / movl $imm,%r
        mx = re.match(r"xorl\s+(%e\w\w), \1$", ins)
        if mx:
            regs[mx.group(1)] = 0
            continue
        mi = re.match(r"movl\s+\$(0x[0-9a-f]+|\d+), (%e\w\w)$", ins)
        if mi:
            regs[mi.group(2)] = int(mi.group(1), 0)
            continue
        mr = re.match(r"movl\s+(%e\w\w), (0x[0-9a-f]+)$", ins)
        if mr and mr.group(1) in regs:
            m1 = True
            imm, dst = regs[mr.group(1)], int(mr.group(2), 16)
        elif m1:
            imm = int(m1.group(1), 0)
            dst = int(m1.group(2), 16)
        else:
            mw = re.match(r"(?!movl)\w+\s+.*(%e\w\w)$", ins)
            if mw:
                regs.pop(mw.group(1), None)
        if m1:
            # attach to the nearest preceding base within 0x30
            for base in reversed(order[-4:]):
                if 0 < dst - base <= 0x2c:
                    fields[base][dst - base] = imm
                    break

    d3names = set()
    if not show_all:
        for root, _, files in os.walk(os.path.join(ROOT, "upstream", "doom3", "neo")):
            for f in files:
                if f.endswith(".cpp"):
                    for mt in re.finditer(r'idCVar\s+\w+\s*\(\s*"(\w+)"', open(os.path.join(root, f), encoding="latin1").read()):
                        d3names.add(mt.group(1))

    groups = {}
    for base in order:
        f = fields[base]
        if f.get(0x2c) != base or 4 not in f:
            continue
        i = bisect.bisect_left(anchor_addrs, f["pc"])
        anchor = anchors[i][1] if i < len(anchors) else "?"
        groups.setdefault(anchor, []).append(base)

    for anchor, bases in groups.items():
        if want and want not in anchor:
            continue
        print(f"// ---- {anchor}")
        for base in bases:
            f = fields[base]
            nm = cstr(m, f.get(4))
            sym = (name_at(base) or f"cvar_{base:x}").lstrip("_")
            args = [quote(nm), quote(cstr(m, f.get(8)) or ""), flagstr(f.get(0x10, 0)), quote(cstr(m, f.get(0xc)) or "")]
            mn, mx = f.get(0x14, 0x3f800000), f.get(0x18, 0xbf800000)
            vs, vc = f.get(0x1c, 0), f.get(0x20, 0)
            comp = completion(name_at(vc)) if vc else None
            if comp == "idCmdSystem::ArgCompletion_Boolean" and f.get(0x10, 0) & 1:
                comp = None  # added by the constructor for CVAR_BOOL
            if vs:
                args.append(name_at(vs) and name_at(vs).lstrip("_") or hex(vs))
                if comp:
                    args.append(comp)
            elif (mn, mx) != (0x3f800000, 0xbf800000) or comp:
                args += [fl(mn), fl(mx)]
                if comp:
                    args.append(comp)
            mark = "" if show_all or nm in d3names else "\t// not in Doom 3"
            print(f"idCVar {sym}( {', '.join(args)} );{mark}")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    a = [x for x in sys.argv[1:] if x != "--all"]
    main(a[0], a[1] if len(a) > 1 else None, "--all" in sys.argv)
