"""Assembly fallback for functions that do not match yet.

The usual matching-decomp arrangement (NONMATCHING / INCLUDE_ASM): every
function is written in C and compiled, but a function whose code does not
match the original yet is linked from the original's instructions instead, so
the binary can be rebuilt byte for byte while the C keeps being worked on.
tools/link.sh runs this on each object's assembly for the functions listed as
DIFF in config/<cfg>/status.txt; the scoreboard still compiles the C.

For each such function the compiled body is replaced with the original's
bytes, written so the linker can place them anywhere:
  * calls and tail jumps leaving the function become `call` / `jmp` to the
    symbol (`L_x$stub` for imported functions, stub added if missing);
  * 32-bit absolute operands that point into the original's data become
    symbol expressions: `L_x$non_lazy_ptr` for imported data, literals and
    strings re-emitted into __literal4/8 and __cstring (ld merges equal ones),
    jump tables rewritten in place to the original's targets, anything else
    the nearest named symbol plus offset;
  * the function's unwind record (FDE) is taken from the original too, or
    dropped when the original has none.
A function is left compiled, with the reason printed, when any of that cannot
be resolved (a reference to another object's static, a table it cannot pair,
an exception table).

The original binary is the user's own copy in orig/; nothing from it is
committed.

Usage: python -I tools/asmfallback.py <in.s> <original> <out.s> <symbol>...
"""
import os
import re
import struct
import subprocess
import sys
from bisect import bisect_right

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from macho import MachO  # noqa: E402

SECTION = re.compile(r"^\s*\.(text|data|const|cstring|literal4|literal8|"
                     r"mod_init_func|mod_term_func|section|static_data|"
                     r"const_data|objc_\w+)\b(.*)$")
LABEL = re.compile(r"^([A-Za-z_.$][\w.$]*):\s*$")
EHZERO = re.compile(r"^\s*([\w.$]+\.eh)\s*=\s*0\s*$")
NAMED = re.compile(r"^\s*\.(globl|private_extern|weak_definition)\s+(\S+)")
INSN = re.compile(r"^\s*([0-9a-f]+):\s((?:[0-9a-f]{2}(?: |\t|$))+)\s*(.*)$")


class Skip(Exception):
    pass


def section_name(m):
    kind, rest = m.group(1), m.group(2)
    if kind == "text":
        return "__text"
    if kind == "section":
        parts = [p.strip() for p in rest.split(",")]
        return parts[1] if len(parts) >= 2 else rest
    return "." + kind


class Original:
    def __init__(self, path):
        self.m = MachO(path)
        self.path = path
        self.secs = [s for s in self.m.sections if s.size]
        named = [(s.value, s.name) for s in self.m.symbols
                 if s.defined and s.value and not s.name.endswith(".eh")]
        named.sort()
        self.addrs = [a for a, _ in named]
        self.names = [n for _, n in named]
        self.byname = {}
        for a, n in named:
            self.byname.setdefault(n, []).append(a)
        # external and private-extern (N_PEXT) symbols can be named from any object
        self.ext = {s.name for s in self.m.symbols if s.defined and (s.type & 0x11)}
        self.eh = {s.name[:-3]: s.value for s in self.m.symbols
                   if s.defined and s.name.endswith(".eh") and s.value}
        # each FDE's function address (pc_begin is pc-relative at +8)
        self.fde_of = {}
        ehs = [x for x in self.m.sections if x.sectname == "__eh_frame"][0]
        raw = self.m.data[ehs.offset:ehs.offset + ehs.size]
        k = 0
        while k + 8 <= len(raw):
            n = struct.unpack_from("<I", raw, k)[0]
            if not n:
                break
            if struct.unpack_from("<I", raw, k + 4)[0]:
                pc = ehs.addr + k + 8 + struct.unpack_from("<i", raw, k + 8)[0]
                self.fde_of[pc & 0xffffffff] = ehs.addr + k
            k += n + 4
        self.eh_all = {}
        for s in self.m.symbols:
            if s.defined and s.name.endswith(".eh") and s.value:
                self.eh_all.setdefault(s.name[:-3], []).append(s.value)
        self.eh_count = {}
        for s in self.m.symbols:
            if s.defined and s.name.endswith(".eh") and s.value:
                self.eh_count[s.name[:-3]] = self.eh_count.get(s.name[:-3], 0) + 1

    def section_at(self, a):
        for s in self.secs:
            if s.addr <= a < s.addr + s.size:
                return s
        return None

    def nearest(self, a):
        k = bisect_right(self.addrs, a) - 1
        return (self.names[k], a - self.addrs[k]) if k >= 0 else (None, 0)

    def disasm(self, name, addr):
        out = subprocess.run(["llvm-objdump", "-d", "--disassemble-symbols=" + name,
                              self.path], capture_output=True, text=True).stdout
        ins = []
        for line in out.splitlines():
            m = INSN.match(line)
            if m:
                ins.append((int(m.group(1), 16), bytes.fromhex(re.sub(r"\s", "", m.group(2))),
                            m.group(3).strip()))
        return ins


def esc(b):
    out = []
    for c in b:
        if c in (0x22, 0x5c):
            out.append("\\" + chr(c))
        elif 0x20 <= c < 0x7f:
            out.append(chr(c))
        else:
            out.append("\\%03o" % c)
    return "".join(out)


class File:
    def __init__(self, lines):
        self.lines = lines
        self.labels = {}
        sect = None
        self.sect_of = []
        for i, l in enumerate(lines):
            m = SECTION.match(l)
            if m:
                sect = section_name(m)
            self.sect_of.append(sect)
            lab = LABEL.match(l)
            if lab:
                self.labels[lab.group(1)] = i
            # data defined without a label line
            d = re.match(r"^\s*\.(lcomm|comm)\s+([\w.$]+)\s*,", l) or \
                re.match(r"^\s*\.zerofill\s+\w+\s*,\s*\w+\s*,\s*([\w.$]+)\s*,", l)
            if d:
                self.labels.setdefault(d.group(d.lastindex), i)

    def block(self, name, sects):
        """(start, end) of a function's body lines: after its label to the
        next function start or section directive."""
        i = self.labels.get(name)
        if i is None or self.sect_of[i] not in sects:
            raise Skip("not found in assembly")
        j = i + 1
        self.islands = []
        while j < len(self.lines):
            l = self.lines[j]
            if SECTION.match(l) and not SECTION.match(l).group(1) == "text":
                # a jump table GCC put in .const partway through the body:
                # skip over it when the body resumes in .text afterwards
                k = j + 1
                while k < len(self.lines) and not SECTION.match(self.lines[k]):
                    t = self.lines[k]
                    lab = LABEL.match(t)
                    if NAMED.match(t) or (lab and not lab.group(1).startswith("L")):
                        break
                    k += 1
                if k < len(self.lines) and SECTION.match(self.lines[k]) and \
                        SECTION.match(self.lines[k]).group(1) == "text":
                    self.islands.append((j, k + 1))
                    j = k + 1
                    continue
            if SECTION.match(l) or EHZERO.match(l) or NAMED.match(l) or \
                    re.match(r"^\s*\.(lcomm|comm|zerofill)\b", l):
                break
            lab = LABEL.match(l)
            if lab and not lab.group(1).startswith("L"):
                break                       # the next function, unaligned
            if l.lstrip().startswith(".align"):
                # a following function start ends the body
                nxt = [x for x in self.lines[j + 1:j + 4] if x.strip()]
                if nxt and (NAMED.match(nxt[0]) or LABEL.match(nxt[0])):
                    break
            j += 1
        return i + 1, j

    def fde(self, name):
        """(start, end, kind) of the function's unwind record lines."""
        eh = name + ".eh"
        for i, l in enumerate(self.lines):
            m = EHZERO.match(l)
            if m and m.group(1) == eh:
                s = i - 1 if NAMED.match(self.lines[i - 1]) else i
                e = i + 1
                if e < len(self.lines) and self.lines[e].lstrip().startswith(".no_dead_strip"):
                    e += 1
                return s, e, "zero"
        i = self.labels.get(eh)
        if i is None:
            return None
        s = i - 1 if NAMED.match(self.lines[i - 1]) else i
        j = i + 1
        while j < len(self.lines):
            l = self.lines[j]
            if SECTION.match(l) or EHZERO.match(l) or (NAMED.match(l) and l.strip().endswith(".eh")):
                break
            lab = LABEL.match(l)
            if lab and lab.group(1).endswith(".eh"):
                break
            j += 1
        # keep a trailing `.no_dead_strip` with its record
        return s, j, "fde"


CODE = ("__text", "__textcoal_nt", "__StaticInit", "__jump_table")


class Names:
    """Symbols of our own plain link of this module. Its data sections sit
    where the original's do, and it keeps the names the original's strip
    dropped, so a data address resolves to the symbol our objects define."""
    def __init__(self, path, orig):
        m = MachO(path)
        v = sorted((s.value, s.name, s.type) for s in m.symbols
                   if s.defined and s.value and not s.name.endswith(".eh"))
        self.addrs = [a for a, _, _ in v]
        self.rows = v
        # anchors: names defined once in both links, per section
        ours = {}
        for a, n, _ in v:
            ours.setdefault(n, []).append(a)
        self.anchors = {}
        osec = {(x.segname, x.sectname): x for x in m.sections}
        for sec in orig.secs:
            t = osec.get((sec.segname, sec.sectname))
            if t is None or sec.sectname in CODE:
                continue
            pts = [(sec.addr, t.addr)]
            for n, aa in orig.byname.items():
                if len(aa) == 1 and len(ours.get(n, ())) == 1 and \
                        sec.addr <= aa[0] < sec.addr + sec.size:
                    pts.append((aa[0], ours[n][0]))
            pts.sort()
            self.anchors[sec.addr] = pts
        self.orig = orig

    def map(self, a):
        """Our address for the original's data address a."""
        sec = self.orig.section_at(a)
        pts = self.anchors.get(sec.addr) if sec else None
        if not pts:
            return None
        k = bisect_right([p[0] for p in pts], a) - 1
        return pts[k][1] + (a - pts[k][0])

    def at(self, a):
        k = bisect_right(self.addrs, a) - 1
        if k < 0:
            return None
        base, name, typ = self.rows[k]
        return name, a - base, typ


class Fallback:
    def __init__(self, orig, f, names=None):
        self.names = names
        self.o = orig
        self.f = f
        self.extra = []        # lines to append (literals, strings, stubs)
        self.stubs = set()
        self.ptrs = set()
        self.n = 0
        have = "\n".join(f.lines)
        self.have_stub = set(re.findall(r"^(L[\w.$]+\$stub):", have, re.M))
        self.have_ptr = set(re.findall(r"^(L[\w.$]+\$non_lazy_ptr):", have, re.M))

    def label(self, kind):
        self.n += 1
        return "Lfb_%s_%d" % (kind, self.n)

    def stub(self, sym):
        name = "L%s$stub" % sym
        if name not in self.have_stub and name not in self.stubs:
            self.stubs.add(name)
            self.extra += ["\t.section __IMPORT,__jump_table,symbol_stubs,"
                           "self_modifying_code+pure_instructions,5",
                           name + ":", "\t.indirect_symbol " + sym,
                           "\thlt ; hlt ; hlt ; hlt ; hlt"]
        return name

    def ptr(self, sym):
        name = "L%s$non_lazy_ptr" % sym
        if name not in self.have_ptr and name not in self.ptrs:
            self.ptrs.add(name)
            self.extra += ["\t.section __IMPORT,__pointers,non_lazy_symbol_pointers",
                           name + ":", "\t.indirect_symbol " + sym, "\t.long\t0"]
        return name

    def local_name(self, name):
        """Our assembly's name for a symbol the original names `name`."""
        if name in self.f.labels:
            return name
        if name in self.o.ext:
            return name            # external: the linker resolves it
        base = name.split(".")[0]
        cands = [l for l in self.f.labels if l.split(".")[0] == base and "." in l]
        if base != name and len(cands) == 1:
            return cands[0]
        raise Skip("reference to %s, a static not in this file" % name)

    def cfstrings(self):
        """CFString text -> its label in this file's __cfstring."""
        if hasattr(self, "_cfs"):
            return self._cfs
        lines, text, self._cfs, sect = self.f.lines, {}, {}, None
        ASC = re.compile(r'^\s*\.ascii\s+"(.*)"\s*$')
        for i, l in enumerate(lines):
            lab = LABEL.match(l)
            if lab and i + 1 < len(lines) and ASC.match(lines[i + 1]):
                k, raw = i + 1, b""
                while k < len(lines) and ASC.match(lines[k]):
                    raw += unesc(ASC.match(lines[k]).group(1))
                    k += 1
                text[lab.group(1)] = raw
        for i, l in enumerate(lines):
            m = SECTION.match(l)
            if m:
                sect = section_name(m)
                continue
            lab = LABEL.match(l)
            if sect == "__cfstring" and lab and i + 3 < len(lines):
                ref = re.match(r"^\s*\.long\s+(\w+)\s*$", lines[i + 3])
                if ref and ref.group(1) in text:
                    self._cfs.setdefault(text[ref.group(1)], lab.group(1))
        return self._cfs

    def data_ref(self, v, tables):
        s = self.o.section_at(v)
        if s is None:
            return None
        sn = s.sectname
        if sn == "__pointers":
            sym = self.o.m.indirect_name(s, v)
            if sym is None:
                # a local pointer: the linker filled in the address it holds
                held = int.from_bytes(self.o.m.read(v - (v - s.addr) % 4, 4), "little")
                name, off = self.o.nearest(held)
                if name is None or off:
                    raise Skip("local non-lazy pointer at 0x%x" % v)
                sym = self.local_name(name)
            return self.ptr(sym)
        if sn in ("__literal4", "__literal8"):
            size = 4 if sn == "__literal4" else 8
            base = v - (v - s.addr) % size
            raw = self.o.m.read(base, size)
            lab = self.label("lit")
            words = ["0x%08x" % int.from_bytes(raw[k:k + 4], "little") for k in range(0, size, 4)]
            self.extra += ["\t" + sn.strip("_").replace("literal", ".literal"),
                           "\t.align %d" % (2 if size == 4 else 3),
                           lab + ":", "\t.long\t" + ", ".join(words)]
            return lab + ("+%d" % (v - base) if v != base else "")
        if sn == "__cstring":
            start = v
            while start > s.addr and self.o.m.read(start - 1, 1) != b"\0":
                start -= 1
            end = v
            while self.o.m.read(end, 1) != b"\0":
                end += 1
            raw = self.o.m.read(start, end - start + 1)
            lab = self.label("str")
            self.extra += ["\t.cstring", lab + ":", '\t.ascii "%s"' % esc(raw)]
            return lab + ("+%d" % (v - start) if v != start else "")
        if sn == "__cfstring":
            # the object's own CFString with the same text: naming the
            # nearest symbol would make another section's symbol undefined
            base = v - (v - s.addr) % 16
            ptr = int.from_bytes(self.o.m.read(base + 8, 4), "little")
            end = ptr
            while self.o.m.read(end, 1) != b"\0":
                end += 1
            lab = self.cfstrings().get(self.o.m.read(ptr, end - ptr + 1))
            if lab:
                return lab + ("+%d" % (v - base) if v != base else "")
        if v in tables:
            return tables[v]
        if v in self.paired:
            return self.paired[v]
        if self.names and sn not in CODE:
            mv = self.names.map(v)
            hit = self.names.at(mv) if mv is not None else None
            if hit:
                name, off, typ = hit
                if name in self.f.labels or typ & 0x11:
                    return name + ("+%d" % off if off else "")
                # non-PIC code cannot address another file's static: this is
                # a number (a structure offset, four characters), kept as is
                return None
        name, off = self.o.nearest(v)
        if name is None:
            return None
        if sn in ("__text", "__textcoal_nt") and off:
            return None                    # code address that is not a symbol
        try:
            return self.local_name(name) + ("+%d" % off if off else "")
        except Skip:
            if sn in ("__const", "__data", "__const_coal"):
                return self.pair_data(v)
            raise

    def pair_data(self, v):
        """Unnamed constant data: take the next label our compiled body uses
        in the same kind of section, if its bytes match the original's."""
        while self.data_labels:
            lab = self.data_labels.pop(0)
            want = self.label_bytes(lab)
            if want is None:
                continue
            got = self.o.m.read(v, len(want))
            if got == want:
                self.paired[v] = lab
                return lab
            raise Skip("data at 0x%x does not match %s" % (v, lab))
        raise Skip("unnamed data at 0x%x with nothing to pair" % v)

    def label_bytes(self, lab):
        """Bytes of a label's .long/.byte/.ascii data in our assembly, or None."""
        i = self.f.labels.get(lab)
        if i is None:
            return None
        out = b""
        for l in self.f.lines[i + 1:]:
            t = l.strip()
            m = re.match(r"\.(long|byte|short)\s+(.*)$", t)
            if m:
                size = {"long": 4, "byte": 1, "short": 2}[m.group(1)]
                for x in m.group(2).split(","):
                    x = x.strip()
                    try:
                        out += (int(x, 0) & ((1 << (8 * size)) - 1)).to_bytes(size, "little")
                    except ValueError:
                        return out or None     # a symbol: compare what came before
                continue
            if t.startswith(".align") or not t:
                if out:
                    break
                continue
            break
        return out or None

    def body(self, name, addr, end, tables):
        ins = self.o.disasm(name, addr)
        ins = [x for x in ins if x[0] < end]
        if not ins or ins[0][0] != addr:
            raise Skip("disassembly failed")
        for (a0, b0, _), (a1, _, _) in zip(ins, ins[1:]):
            if a0 + len(b0) != a1:
                raise Skip("disassembly has a gap at 0x%x" % (a0 + len(b0)))
        # drop alignment padding after the last real instruction
        while ins and ins[-1][1] in (b"\x90", b"\x66\x90") and len(ins) > 1:
            ins.pop()
        out = []
        for a, b, t in ins:
            op = b[0]
            if op in (0xe8, 0xe9) and len(b) == 5:
                tgt = (a + 5 + int.from_bytes(b[1:], "little", signed=True)) & 0xffffffff
                if not (addr <= tgt < end):
                    out.append("\t%s\t%s" % ("call" if op == 0xe8 else "jmp", self.code_ref(tgt)))
                    continue
            if op == 0x0f and len(b) == 6 and 0x80 <= b[1] <= 0x8f:
                tgt = (a + 6 + int.from_bytes(b[2:], "little", signed=True)) & 0xffffffff
                if not (addr <= tgt < end):
                    raise Skip("conditional jump out of the function")
            out += self.encode(a, b, t, tables, addr, end)
        return out, ins[-1][0] + len(ins[-1][1]) - addr

    def code_ref(self, tgt):
        s = self.o.section_at(tgt)
        if s is not None and s.sectname == "__jump_table":
            sym = self.o.m.indirect_name(s, tgt)
            if sym is None:
                raise Skip("local stub at 0x%x" % tgt)
            return self.stub(sym)
        name, off = self.o.nearest(tgt)
        if name is None or off:
            raise Skip("call into the middle of %s" % name)
        return self.local_name(name)

    def encode(self, a, b, t, tables, fstart, fend):
        """Raw bytes of one instruction, with absolute address fields as symbols."""
        fields = []
        for k in range(1, len(b) - 3):
            v = int.from_bytes(b[k:k + 4], "little")
            if v < 0x1000 or ("0x%x" % v) not in t:
                continue
            # a displacement our compiled body also has as a plain number is a
            # structure offset (idSessionLocal is over 7 MB), not an address
            if v in self.numbers and re.search(r"0x%x\(%%e" % v, t):
                continue
            if fstart <= v < fend:
                fields.append((k, "%s+%d" % (self.fname, v - fstart)))
                continue
            ref = self.data_ref(v, tables)
            if ref is not None:
                fields.append((k, ref))
        out, k = [], 0
        for pos, ref in sorted(fields):
            if pos < k:
                continue
            if pos > k:
                out.append("\t.byte\t" + ", ".join("0x%02x" % x for x in b[k:pos]))
            out.append("\t.long\t" + ref)
            k = pos + 4
        if k < len(b):
            out.append("\t.byte\t" + ", ".join("0x%02x" % x for x in b[k:]))
        return out

    def tables(self, name, addr, end, start, stop):
        """Pair the original's jump tables with ours and rewrite ours."""
        ins = self.o.disasm(name, addr)
        orig_t = []
        for a, b, t in ins:
            m = re.search(r"jmpl\s+\*0x([0-9a-f]+)\(,%e\w+,4\)", t)
            if m:
                orig_t.append(int(m.group(1), 16))
        body = "\n".join(self.f.lines[start:stop])
        ours = re.findall(r"jmp\s+\*(L\w+)\(,%e\w+,4\)", body)
        if len(ours) != len(orig_t):
            raise Skip("jump tables: %d ours, %d original" % (len(ours), len(orig_t)))
        result = {}
        for lab, ta in zip(ours, orig_t):
            i = self.f.labels.get(lab)
            if i is None:
                raise Skip("jump table %s not found" % lab)
            j = i + 1
            entries = []
            while j < len(self.f.lines) and self.f.lines[j].strip().startswith(".long"):
                entries.append(j)
                j += 1
            for k, line_no in enumerate(entries):
                v = int.from_bytes(self.o.m.read(ta + 4 * k, 4), "little")
                if not (addr <= v < end):
                    raise Skip("jump table entry outside the function")
                self.f.lines[line_no] = "\t.long\t%s+%d" % (self.fname, v - addr)
            result[ta] = lab
        return result

    def uleb(self, k):
        n, shift = 0, 0
        while True:
            x = self.o.m.read(k, 1)[0]
            k += 1
            n |= (x & 0x7f) << shift
            shift += 7
            if not x & 0x80:
                return n, k

    def sleb(self, k):
        n, shift = 0, 0
        while True:
            x = self.o.m.read(k, 1)[0]
            k += 1
            n |= (x & 0x7f) << shift
            shift += 7
            if not x & 0x80:
                if x & 0x40:
                    n -= 1 << shift
                return n, k

    def lsda(self, at):
        """The original's exception table at `at`: its bytes, with the type
        table's typeinfo pointers (absolute, encoding 0) as symbol lines."""
        m = self.o.m
        if m.read(at, 1)[0] != 0xff:
            raise Skip("exception table with a landing-pad base")
        tenc = m.read(at + 1, 1)[0]
        k = at + 2
        base = None
        if tenc != 0xff:
            if tenc != 0x00:
                raise Skip("type table encoding 0x%x" % tenc)
            off, k = self.uleb(k)
            base = k + off
        if m.read(k, 1)[0] != 0x03:
            raise Skip("call-site encoding")
        n, cs = self.uleb(k + 1)
        if n % 13:
            raise Skip("call-site table size")
        acts = [int.from_bytes(m.read(cs + i + 12, 1), "little") for i in range(0, n, 13)]
        end = cs + n
        # action records: (filter, next) pairs; follow every chain used
        maxf, top = 0, end
        todo = [end + a - 1 for a in acts if a]
        seen = set()
        while todo:
            p = todo.pop()
            if p in seen:
                continue
            seen.add(p)
            f, q = self.sleb(p)
            nxt, r = self.sleb(q)
            top = max(top, r)
            if f < 0:
                raise Skip("exception specification in the table")
            maxf = max(maxf, f)
            if nxt:
                todo.append(q + nxt)
        if base is None:
            if maxf:
                raise Skip("filters without a type table")
            return m.read(at, top - at), {}
        types = {}
        for i in range(1, maxf + 1):
            p = base - 4 * i
            v = int.from_bytes(m.read(p, 4), "little")
            if v:
                name, off = self.o.nearest(v)
                if name is None or off:
                    raise Skip("typeinfo pointer 0x%x" % v)
                types[p - at] = self.local_name(name)
        return m.read(at, base - at), types

    @staticmethod
    def lsda_lines(data, types):
        out, k = [], 0
        for p in sorted(types) + [len(data)]:
            chunk = data[k:p]
            for j in range(0, len(chunk), 16):
                out.append("\t.byte\t" + ", ".join("0x%02x" % x for x in chunk[j:j + 16]))
            if p < len(data):
                out.append("\t.long\t" + types[p])
            k = p + 4
        return out

    def fde_lines(self, name, fend, ours):
        ea = self.o.eh.get(name)
        if ea is None:
            # no unwind record: keep the symbol's visibility as compiled
            # (an exported function's `.eh` is exported too)
            vis = [l for l in ours.split("\n")
                   if re.match(r"^\s*\.(globl|private_extern|weak_definition)\s+%s\.eh\s*$" % re.escape(name), l)]
            return vis + ["%s.eh = 0" % name], None
        raw = self.o.m.read(ea, 4)
        length = int.from_bytes(raw, "little")
        rec = self.o.m.read(ea, length + 4)
        # CIE 'zPLR': after pc_range comes the augmentation length, then the
        # LSDA pointer (pc-relative) when the function has an exception table
        aug = rec[16]
        lsda = None
        if aug and rec[17:21] == b"\0\0\0\0":
            aug = 0                     # augmentation with a null LSDA: raw bytes
        if aug:
            if aug != 4:
                raise Skip("unwind augmentation of %d bytes" % aug)
            m = re.search(r"\.long\s+(LLSDA\w+)-\.", ours)
            at = (ea + 17 + int.from_bytes(rec[17:21], "little", signed=True)) & 0xffffffff
            data, types = self.lsda(at)
            if m:
                lsda = (m.group(1), (data, types))
            else:
                # ours has none: add the original's table
                lab = self.label("lsda")
                self.extra += ["\t.section __DATA,__gcc_except_tab", lab + ":"] + \
                    self.lsda_lines(data, types)
                lsda = (lab, None)
        lab = self.label("fde")
        # the record's visibility as in the original: exported, private
        # extern, or none (a static function)
        if not hasattr(self.o, "ehtype"):
            self.o.ehtype = {s.name: s.type for s in self.o.m.symbols if s.name.endswith(".eh")}
        t = self.o.ehtype.get(name + ".eh", 0x1f)
        vis = [".globl %s.eh" % name] if (t & 0x11) == 0x01 else \
              ["\t.private_extern %s.eh" % name] if t & 0x10 else []
        out = vis + ["%s.eh:" % name,
               "\t.long\t0x%x" % length,
               lab + ":",
               "\t.long\t%s-EH_frame1" % lab,
               "\t.long\t%s-." % name,
               "\t.long\t0x%x" % int.from_bytes(rec[12:16], "little")]
        rest = rec[16:]
        if lsda:
            out.append("\t.byte\t0x4")
            out.append("\t.long\t%s-." % lsda[0])
            rest = rec[21:]
        if rest:
            out.append("\t.byte\t" + ", ".join("0x%02x" % x for x in rest))
        return out, lsda

    def apply(self, name):
        self.fname = name
        addrs = self.o.byname.get(name)
        if not addrs or len(addrs) != 1:
            raise Skip("not one definition in the original")
        addr = addrs[0]
        k = self.o.addrs.index(addr)
        sec = self.o.section_at(addr)
        end = self.o.addrs[k + 1] if k + 1 < len(self.o.addrs) else sec.addr + sec.size
        end = min(end, sec.addr + sec.size)
        start, stop = self.f.block(name, ("__text", "__textcoal_nt"))
        islands = list(self.f.islands)
        self.numbers = set()
        for x in re.findall(r"(?<![\w$.+-])(-?(?:0x[0-9a-fA-F]+|\d+))(?=\(|,|$|\s)",
                            "\n".join(self.f.lines[start:stop])):
            self.numbers.add(int(x, 0) & 0xffffffff)
        # labels of constant data our compiled body uses, in order of first use
        self.paired = {}
        self.data_labels = []
        for lab in re.findall(r"\b(LC?\w+)\b", "\n".join(self.f.lines[start:stop])):
            i = self.f.labels.get(lab)
            if i is not None and self.f.sect_of[i] in (".const", "__const", ".data", "__data") \
                    and lab not in self.data_labels:
                self.data_labels.append(lab)
        snapshot = list(self.f.lines)
        try:
            tables = self.tables(name, addr, end, start, stop)
            new, size = self.body(name, addr, end, tables)
            inisl = {k for a, b in islands for k in range(a, b)}
            body = "\n".join(l for k, l in enumerate(self.f.lines[start:stop], start)
                             if k not in inisl)
            # labels of the old body used elsewhere (other than its FDE)
            used = [l for l in re.findall(r"^(L\w+):", body, re.M)]
            got = self.f.fde(name)
            if got is None:
                if name in self.o.eh:
                    raise Skip("original has an unwind record, ours has none")
                got = (stop, stop, "none")
            fs, fe, kind = got
            fde_text = "\n".join(self.f.lines[fs:fe])
            inisland = {k for a, b in islands for k in range(a, b)}
            gone = lambda k: (start <= k < stop and k not in inisland) or fs <= k < fe
            keep = [l for k, l in enumerate(self.f.lines) if not gone(k)]
            m = re.search(r"\.long\s+(LLSDA\w+)-\.", fde_text)
            if m and m.group(1) in self.f.labels:
                a = self.f.labels[m.group(1)] + 1
                b = a
                while b < len(self.f.lines) and not SECTION.match(self.f.lines[b]) \
                        and not LABEL.match(self.f.lines[b]):
                    b += 1
                drop = set(self.f.lines[a:b])
                keep = [l for k, l in enumerate(self.f.lines)
                        if not (gone(k) or a <= k < b)]
            rest = "\n".join(keep)
            for l in used:
                if re.search(r"\b%s\b" % re.escape(l), rest):
                    raise Skip("label %s of the old body is used elsewhere" % l)
            fde, lsda = self.fde_lines(name, end, fde_text) if kind != "none" else ([], None)
            lsda_span = None
            ours_lsda = re.search(r"\.long\s+(LLSDA\w+)-\.", fde_text)
            if ours_lsda and not (lsda and lsda[1] is not None):
                lsda = (ours_lsda.group(1), b"")      # ours only: empty it
            if lsda and lsda[1] is not None:
                i = self.f.labels.get(lsda[0])
                if i is None:
                    raise Skip("exception table %s not found" % lsda[0])
                j = i + 1
                while j < len(self.f.lines) and not SECTION.match(self.f.lines[j]) \
                        and not LABEL.match(self.f.lines[j]):
                    j += 1
                lsda_span = (i + 1, j)
        except Skip:
            self.f.lines = snapshot
            raise
        # jump tables kept from the old body, as tables() rewrote them
        island_lines = [l for a, b in islands for l in self.f.lines[a:b]]
        # replace from the end of the file backwards: FDE, exception table, body
        if kind == "zero" and fde and not fde[-1].endswith("= 0"):
            # ours had no record: the new one goes after the CIE, at the end
            # of the object's __eh_frame
            self.extra += ["\t.section __TEXT,__eh_frame,coalesced,"
                           "no_toc+strip_static_syms+live_support"] + fde
            fde = []
        spans = [(fs, fe, fde), (start, stop, None)]
        if lsda_span:
            spans.append((lsda_span[0], lsda_span[1],
                          self.lsda_lines(*lsda[1]) if lsda[1] else []))
            # the old body's labels the dropped lines used are gone with them
        for a, b, repl in sorted(spans, key=lambda x: -x[0]):
            if repl is None:
                repl = ["\t# DECOMP: NONMATCHING, original instructions (tools/asmfallback.py)"] + \
                    new + island_lines
            self.f.lines[a:b] = repl
        self.f = File(self.f.lines)
        return size


def refcount(lines):
    refs = {}
    for name in re.findall(r"(L[\w.$]+)", "\n".join(lines)):
        refs[name] = refs.get(name, 0) + 1
    return refs


def prune(lines, before):
    """Drop stub, non-lazy pointer and literal entries that nothing refers to
    any more: the replaced bodies were their only users, and the linker keeps
    every stub and every unique literal it is given."""
    refs = refcount(lines)
    out, i, sect = [], 0, None
    while i < len(lines):
        l = lines[i]
        m = SECTION.match(l)
        if m:
            sect = section_name(m)
        lab = LABEL.match(l)
        if lab and refs.get(lab.group(1), 0) == 1 and before.get(lab.group(1), 0) > 1:
            name = lab.group(1)
            n = None
            if sect in ("__jump_table", "__pointers") and \
                    (name.endswith("$stub") or name.endswith("$non_lazy_ptr")):
                n = 3                 # label, .indirect_symbol, body
            elif sect in (".literal4", ".literal8", ".cstring") and name.startswith("LC"):
                n = 1                 # label and its data lines
                while i + n < len(lines) and re.match(r"^\s*\.(long|ascii|byte|quad|short)\b", lines[i + n]):
                    n += 1
            if n and all(not LABEL.match(x) and not SECTION.match(x) for x in lines[i + 1:i + n]):
                i += n
                continue
        out.append(l)
        i += 1
    return out


def lcomm_order(lines, o):
    """Put the file's .lcomm statics in the original's address order. GCC
    emits function-local statics in the order it compiles the functions,
    and the functions linked from the original no longer decide it. Only
    names defined once in the original move; the rest keep their slots."""
    pat = re.compile(r"^\.lcomm\s+([\w.$]+)\s*,")
    slots = [(i, pat.match(l).group(1)) for i, l in enumerate(lines) if pat.match(l)]
    movable = [(i, n) for i, n in slots if len(o.byname.get(n, ())) == 1]
    order = sorted(movable, key=lambda x: o.byname[x[1]][0])
    text = {i: lines[i] for i, _ in movable}
    out = list(lines)
    for (i, _), (j, _) in zip(movable, order):
        out[i] = text[j]
    return out


FDE_LINE = re.compile(r"^\s*(\.set|\.long|\.byte|\.align|\.no_dead_strip)\b|^(LSFDE|LASFDE|LEFDE|Lfb_fde)\w*:\s*$")


def eh_order(lines, o):
    """Put the object's unwind records (FDEs) in the original's order and
    after its CIE: the fallback writes new ones at the end of the file."""
    starts = []
    for i, l in enumerate(lines):
        n = NAMED.match(l)
        lab = LABEL.match(l)
        name = n.group(2) if n else (lab.group(1) if lab else None)
        if not name or not name.endswith(".eh"):
            continue
        if lab and i and NAMED.match(lines[i - 1]) and NAMED.match(lines[i - 1]).group(2) == name:
            continue
        nxt = lines[i + 1] if i + 1 < len(lines) else ""
        if n and not (LABEL.match(nxt) and LABEL.match(nxt).group(1) == name):
            continue                    # `.globl X.eh` before `X.eh = 0`
        starts.append((i, name))
    if not starts:
        return lines
    blocks = []
    for i, name in starts:
        j = i + 1
        if NAMED.match(lines[i]):
            j += 1                      # its label
        while j < len(lines) and FDE_LINE.match(lines[j]):
            if LABEL.match(lines[j]) and LABEL.match(lines[j]).group(1).endswith(".eh"):
                break
            j += 1
        blocks.append((i, j, name))
    # unique names fix the object's range in the original; a static name
    # defined in many objects (___tcf_0) takes its address inside that range
    uniq = [o.eh[n[:-3]] for _, _, n in blocks if o.eh_count.get(n[:-3]) == 1]
    lo, hi = (min(uniq), max(uniq)) if uniq else (0, 0)
    span = 0x400
    # a static name defined in many objects (___tcf_0): the copy of the
    # function nearest the closest uniquely named function in this file,
    # and that copy's FDE
    labs, sect = [], None
    for k2, l in enumerate(lines):
        m = SECTION.match(l)
        if m:
            sect = section_name(m)
            continue
        lab = LABEL.match(l)
        if lab and not lab.group(1).endswith(".eh") and not lab.group(1).startswith("L"):
            labs.append((k2, lab.group(1), sect))
    where = {n: (k2, sc) for k2, n, sc in labs}
    anchors = [(k2, o.byname[n][0], sc) for k2, n, sc in labs
               if len(o.byname.get(n, [])) == 1]
    def dup_fde(name):
        cands = o.byname.get(name, [])
        if not cands or name not in where:
            return None
        here, sc = where[name]
        same = [x for x in anchors if x[2] == sc]
        if not same:
            return None
        line, near, _ = min(same, key=lambda x: abs(x[0] - here))
        # the copy on the same side of the anchor as in this file
        side = [c for c in cands if (c < near) == (here < line)]
        if not side:
            return None
        return o.fde_of.get(min(side, key=lambda c: abs(c - near)))
    key, last = [], -1
    for k, (_, _, name) in enumerate(blocks):
        cands = o.eh_all.get(name[:-3], [])
        a = cands[0] if len(cands) == 1 else dup_fde(name[:-3])
        if a is not None:
            last = a
        key.append((last, k))
    order = [b for _, b in sorted(zip(key, blocks))]
    if order == blocks:
        return lines
    drop = set()
    for i, j, _ in blocks:
        drop.update(range(i, j))
    out = [l for k, l in enumerate(lines) if k not in drop]
    out.append("\t.section __TEXT,__eh_frame,coalesced,no_toc+strip_static_syms+live_support")
    for i, j, _ in order:
        out += lines[i:j]
    return out


def unesc(t):
    """Bytes of an .ascii operand."""
    out, i = bytearray(), 0
    while i < len(t):
        c = t[i]
        if c == "\\" and i + 1 < len(t):
            n = t[i + 1]
            if n in "01234567":
                j = i + 1
                while j < len(t) and j < i + 4 and t[j] in "01234567":
                    j += 1
                out.append(int(t[i + 1:j], 8) & 0xff)
                i = j
                continue
            out.append({"n": 10, "t": 9, "r": 13, "\"": 34, "\\": 92}.get(n, ord(n)))
            i += 2
            continue
        out.append(ord(c))
        i += 1
    return bytes(out)


def cstring_order(lines, o):
    """Put the object's strings in the original's __cstring order."""
    if not hasattr(o, "cstr"):
        sec = [x for x in o.m.sections if x.sectname == "__cstring"][0]
        data = o.m.data[sec.offset:sec.offset + sec.size]
        o.cstr, k = {}, 0
        for piece in data.split(b"\0"):
            o.cstr.setdefault(piece + b"\0", k)
            k += len(piece) + 1
    sect, slots = None, []
    ASC = re.compile(r'^\s*\.ascii\s+"(.*)"\s*$')
    for i, l in enumerate(lines):
        m = SECTION.match(l)
        if m:
            sect = section_name(m)
            continue
        lab = LABEL.match(l)
        if sect == ".cstring" and lab and i + 1 < len(lines) and ASC.match(lines[i + 1]):
            # GCC splits a long string over several .ascii lines
            k, raw = i + 1, b""
            while k < len(lines) and ASC.match(lines[k]):
                raw += unesc(ASC.match(lines[k]).group(1))
                k += 1
            if raw in o.cstr:
                slots.append((i, k, o.cstr[raw]))
    want = sorted(slots, key=lambda x: x[2])
    if want == slots:
        return lines
    out, prev = [], 0
    for (i, k, _), (a, b, _) in zip(slots, want):
        out += lines[prev:i] + lines[a:b]
        prev = k
    return out + lines[prev:]


def lsda_map(o):
    """name -> the original's LSDA address, for functions defined once."""
    if hasattr(o, "lsda_by_name"):
        return o.lsda_by_name
    ehs = [x for x in o.m.sections if x.sectname == "__eh_frame"][0]
    raw = o.m.data[ehs.offset:ehs.offset + ehs.size]
    at = {}
    for n, aa in o.byname.items():
        if len(aa) == 1:
            at[aa[0]] = n
    o.lsda_by_name, augs, k = {}, {}, 0
    while k + 8 <= len(raw):
        n = struct.unpack_from("<I", raw, k)[0]
        if not n:
            break
        cp = struct.unpack_from("<I", raw, k + 4)[0]
        if cp == 0:
            augs[k] = raw[k + 9:raw.index(b"\0", k + 9)]
        elif b"L" in augs.get(k + 4 - cp, b"") and raw[k + 16] >= 4:
            pc = (ehs.addr + k + 8 + struct.unpack_from("<i", raw, k + 8)[0]) & 0xffffffff
            lsda = (ehs.addr + k + 17 + struct.unpack_from("<i", raw, k + 17)[0]) & 0xffffffff
            if lsda and pc in at:
                o.lsda_by_name[at[pc]] = lsda
        k += n + 4
    return o.lsda_by_name


def except_order(lines, o):
    """Put the object's exception tables in the original's order: GCC
    writes each after its function, so a moved function leaves its table
    behind in its old slot."""
    m = lsda_map(o)
    fname, func_of = None, {}
    for i, l in enumerate(lines):
        lab = LABEL.match(l)
        if not lab:
            continue
        n = lab.group(1)
        if not n.startswith("L") and not n.startswith("GCC_except") and not n.endswith(".eh"):
            fname = n
        elif n.startswith("LFB"):
            func_of[n[3:]] = fname
    blocks = []
    for i, l in enumerate(lines):
        lab = LABEL.match(l)
        if not (lab and lab.group(1).startswith("GCC_except_table")):
            continue
        j = i + 1
        while j < len(lines) and not SECTION.match(lines[j]) and \
                not (LABEL.match(lines[j]) and LABEL.match(lines[j]).group(1).startswith("GCC_except_table")):
            j += 1
        nl = LABEL.match(lines[i + 1]) if i + 1 < len(lines) else None
        f = func_of.get(nl.group(1)[5:]) if nl and nl.group(1).startswith("LLSDA") else None
        blocks.append((i, j, m.get(f), f))
    if len(blocks) < 2:
        return lines
    # a weak function whose kept copy came from another object: the table
    # here is an orphan, which stays after the table before it
    weak = {mm.group(1) for mm in (re.match(r"^\s*\.weak_definition\s+(\S+)", l) for l in lines) if mm}
    own = [a for _, _, a, f in blocks if a is not None and f not in weak]
    if own:
        lo, hi = min(own), max(own)
        sec = [x for x in o.m.sections if x.sectname == "__gcc_except_tab"][0]
        tab = o.m.data[sec.offset:sec.offset + sec.size]
        taken, fixed = set(own), []
        for i, j, a, f in blocks:
            if f in weak and a is not None and not lo <= a <= hi:
                # find this object's own copy: the kept copy's bytes, nearest
                # to the object's other tables
                k = a - sec.addr
                n = 4 + tab[k + 3] if tab[k:k + 3] == b"\xff\xff\x03" and tab[k + 3] < 0x80 else 0
                hits = []
                if n:
                    w0, w1 = max(0, lo - sec.addr - 0x400), min(len(tab), hi - sec.addr + 0x400)
                    q = tab.find(tab[k:k + n], w0, w1)
                    while q >= 0:
                        if sec.addr + q not in taken:
                            hits.append(sec.addr + q)
                        q = tab.find(tab[k:k + n], q + 1, w1)
                dist = lambda v: lo - v if v < lo else (v - hi if v > hi else 0)
                a = min(hits, key=dist) if hits else None
                if a is not None:
                    taken.add(a)
            fixed.append((i, j, a, f))
        blocks = fixed
    blocks = [(i, j, a) for i, j, a, f in blocks]
    key, last = [], -1
    for k, (_, _, a) in enumerate(blocks):
        if a is not None:
            last = a
        key.append((last, k))
    want = [b for _, b in sorted(zip(key, blocks), key=lambda x: x[0])]
    if want == blocks:
        return lines
    # the GCC_except_tableN labels stay in their slots: GCC numbers them in
    # the order it writes them, so the numbers ascend with the address
    out, prev = [], 0
    for (i, j, _), (a, b, _) in zip(blocks, want):
        out += lines[prev:i + 1] + lines[a + 1:b]
        prev = j
    return out + lines[prev:]


def literal_order(lines, o):
    """Put the object's 4- and 8-byte literals in the original's order."""
    if not hasattr(o, "lits"):
        o.lits = {}
        for name, w in (("__literal4", 4), ("__literal8", 8)):
            sec = [x for x in o.m.sections if x.sectname == name][0]
            data, d = o.m.data[sec.offset:sec.offset + sec.size], {}
            for k in range(0, len(data) - w + 1, w):
                d.setdefault(data[k:k + w], k)
            o.lits["." + name[2:]] = d
    LONG = re.compile(r"^\s*\.long\s+(\S+(?:\s*,\s*\S+)*)\s*$")
    out, sect = list(lines), None
    groups = {}
    for i, l in enumerate(lines):
        m = SECTION.match(l)
        if m:
            sect = section_name(m)
            continue
        lab = LABEL.match(l)
        if sect in o.lits and lab:
            k, raw = i + 1, b""
            while k < len(lines) and LONG.match(lines[k]):
                for v in LONG.match(lines[k]).group(1).split(","):
                    raw += struct.pack("<I", int(v.strip(), 0) & 0xffffffff)
                k += 1
            if raw in o.lits[sect]:
                groups.setdefault(sect, []).append((i, k, o.lits[sect][raw]))
    slots = sorted(x for g in groups.values() for x in g)
    want = {}
    for g in groups.values():
        for slot, w in zip(g, sorted(g, key=lambda x: x[2])):
            want[slot[0]] = w
    if all(want[i][0] == i for i, _, _ in slots):
        return lines
    out, prev = [], 0
    for i, k, _ in slots:
        a, b, _ = want[i]
        out += lines[prev:i] + lines[a:b]
        prev = k
    return out + lines[prev:]


def jumptable_order(lines, o):
    """Put the object's jump tables (in __TEXT,__const) in the original's
    order: GCC writes each after its function, so a moved function leaves
    its table behind."""
    import bisect
    if not hasattr(o, "tconst"):
        sec = [x for x in o.m.sections if x.segname == "__TEXT" and x.sectname == "__const"][0]
        o.tconst = (sec.addr, o.m.data[sec.offset:sec.offset + sec.size])
    base, data = o.tconst
    words = struct.unpack_from("<%dI" % (len(data) // 4), data)
    owner, fname, sect = {}, None, None
    for l in lines:
        m = SECTION.match(l)
        if m:
            sect = section_name(m)
            continue
        lab = LABEL.match(l)
        if not lab:
            continue
        n = lab.group(1)
        if sect in ("__text", "__textcoal_nt") and not n.startswith("L") and not n.endswith(".eh"):
            fname = n
        elif sect in ("__text", "__textcoal_nt"):
            owner[n] = fname
    LONG = re.compile(r"^\s*\.long\s+(L\w+)\s*$")
    NUM = re.compile(r"^\s*\.long\s+(-?(?:0x)?[0-9a-fA-F]+(?:\s*,\s*-?(?:0x)?[0-9a-fA-F]+)*)\s*$")
    def start(i):
        # the .align before a block moves with it
        return i - 1 if i and re.match(r"^\s*\.align\b", lines[i - 1]) else i
    blocks, sect = [], None
    for i, l in enumerate(lines):
        m = SECTION.match(l)
        if m:
            sect = section_name(m)
            continue
        lab = LABEL.match(l)
        if sect == ".const" and lab and i + 1 < len(lines) and LONG.match(lines[i + 1]):
            k = i + 1
            while k < len(lines) and LONG.match(lines[k]):
                k += 1
            blocks.append([start(i), k, owner.get(LONG.match(lines[i + 1]).group(1)), k - i - 1])
        elif sect == ".const" and lab and i + 1 < len(lines) and NUM.match(lines[i + 1]):
            # constant data GCC put here (a sign mask): found by its bytes
            k, raw = i + 1, b""
            while k < len(lines) and NUM.match(lines[k]):
                for v in NUM.match(lines[k]).group(1).split(","):
                    raw += struct.pack("<I", int(v.strip(), 0) & 0xffffffff)
                k += 1
            blocks.append([start(i), k, raw, 0])
    if len(blocks) < 2:
        return lines
    def runs(fn, n):
        out = []
        for a0 in o.byname.get(fn, []):
            j = bisect.bisect_right(o.addrs, a0)
            end = o.addrs[j] if j < len(o.addrs) else a0 + 0x100000
            for w in range(len(words) - n + 1):
                if all(a0 <= words[w + t] < end for t in range(n)):
                    out.append(base + 4 * w)
        return sorted(set(out))
    def found(raw):
        out, k = [], data.find(raw)
        while k >= 0:
            if k % 4 == 0:
                out.append(base + k)
            k = data.find(raw, k + 1)
        return out
    cands = [found(b[2]) if isinstance(b[2], bytes) else runs(b[2], b[3]) if b[2] else []
             for b in blocks]
    # a function with several tables takes its runs in order
    seen = {}
    for b, c in zip(blocks, cands):
        if isinstance(b[2], str) and len(o.byname.get(b[2], [])) == 1:
            k = seen.get(b[2], 0)
            seen[b[2]] = k + 1
            c[:] = c[k:k + 1] if k < len(c) else []
    fixed = [c[0] for b, c in zip(blocks, cands) if len(c) == 1 and isinstance(b[2], str)]
    if not fixed and all(isinstance(b[2], bytes) for b in blocks):
        # constant data only: in the order of the functions that use it
        users, fname, sect = {}, None, None
        labs = {LABEL.match(lines[b[0] + (1 if lines[b[0]].strip().startswith(".align") else 0)]).group(1)
                for b in blocks}
        for l in lines:
            m = SECTION.match(l)
            if m:
                sect = section_name(m)
                continue
            lab = LABEL.match(l)
            if lab and sect in ("__text", "__textcoal_nt") and not lab.group(1).startswith("L") \
                    and not lab.group(1).endswith(".eh"):
                fname = lab.group(1)
                continue
            if sect in ("__text", "__textcoal_nt") and fname:
                for t in re.findall(r"\b(LC\d+)\b", l):
                    if t in labs:
                        aa = o.byname.get(fname, [])
                        if len(aa) == 1:
                            users[t] = min(users.get(t, aa[0]), aa[0])
        keys = []
        for b in blocks:
            t = LABEL.match(lines[b[0] + (1 if lines[b[0]].strip().startswith(".align") else 0)]).group(1)
            keys.append(users.get(t))
        if None in keys:
            return lines
        want = [b for _, b in sorted(zip(keys, blocks), key=lambda x: x[0])]
        if want == blocks:
            return lines
        out, prev = [], 0
        for (i, j, _, _), (a2, b2, _, _) in zip(blocks, want):
            out += lines[prev:i] + lines[a2:b2]
            prev = j
        return out + lines[prev:]
    if not fixed:
        return lines
    lo, hi = min(fixed), max(fixed)
    # constant data: only when its bytes occur once near the tables
    for b, c in zip(blocks, cands):
        if isinstance(b[2], bytes):
            near = [x for x in c if lo - 0x200 <= x <= hi + 0x200]
            c[:] = near if len(near) == 1 else []
    # constant data without a place of its own goes after the last table
    # of a function the original emits before the function using it
    funcs, sect = [], None
    for k2, l in enumerate(lines):
        m = SECTION.match(l)
        if m:
            sect = section_name(m)
            continue
        lab = LABEL.match(l)
        if lab and sect in ("__text", "__textcoal_nt") and not lab.group(1).startswith("L") \
                and not lab.group(1).endswith(".eh"):
            funcs.append((k2, lab.group(1)))
    def faddr(fn):
        aa = o.byname.get(fn, []) if fn else []
        return aa[0] if len(aa) == 1 else None
    tables = [(faddr(b[2]), c[0]) for b, c in zip(blocks, cands)
              if isinstance(b[2], str) and len(c) == 1 and faddr(b[2]) is not None]
    for b, c in zip(blocks, cands):
        if isinstance(b[2], bytes) and not c:
            nxt = [f for k2, f in funcs if k2 > b[1]]
            fa = faddr(nxt[0]) if nxt else None
            before = [t for f, t in tables if fa is not None and f < fa]
            if before:
                c[:] = [max(before) + 1]
    key, last = [], -1
    for k, c in enumerate(cands):
        if len(c) == 1:
            a = c[0]
        elif c:
            inside = [x for x in c if lo - 0x400 <= x <= hi + 0x400] or c
            a = min(inside, key=lambda x: abs(x - max(last, lo)))
        else:
            a = None
        if a is not None:
            last = a
        key.append((last, k))
    want = [b for _, b in sorted(zip(key, blocks), key=lambda x: x[0])]
    if want == blocks:
        return lines
    out, prev = [], 0
    for (i, j, _, _), (a, b, _, _) in zip(blocks, want):
        out += lines[prev:i] + lines[a:b]
        prev = j
    return out + lines[prev:]


def data_order(lines, o):
    """Put the object's .data variables in the original's order. GCC writes
    a function's static right after the function, so moved functions leave
    them behind."""
    blocks, i = [], 0
    while i < len(lines):
        m = SECTION.match(lines[i])
        if not (m and section_name(m) == ".data"):
            i += 1
            continue
        j = i + 1
        while j < len(lines) and not SECTION.match(lines[j]):
            j += 1
        labs = [LABEL.match(l).group(1) for l in lines[i + 1:j]
                if LABEL.match(l) and not LABEL.match(l).group(1).startswith("L")]
        if labs:
            aa = o.byname.get(labs[0], [])
            blocks.append((i + 1, j, aa[0] if len(aa) == 1 else None))
        i = j
    if len(blocks) < 2:
        return lines
    key, last = [], -1
    for k, (_, _, a) in enumerate(blocks):
        if a is not None:
            last = a
        key.append((last, k))
    want = [b for _, b in sorted(zip(key, blocks), key=lambda x: x[0])]
    if want == blocks:
        return lines
    out, prev = [], 0
    for (i, j, _), (a, b, _) in zip(blocks, want):
        out += lines[prev:i] + lines[a:b]
        prev = j
    return out + lines[prev:]


def indirect_order(lines, o):
    """Put stub and non-lazy pointer entries in the original's table order:
    the linker lays them out in the order the objects list them, and the
    fallback bodies add and drop some."""
    rank = {}
    for sect, size in (("__jump_table", 5), ("__pointers", 4)):
        for sec in o.m.sections:
            if sec.sectname == sect:
                for k in range(sec.size // size):
                    n = o.m.indirect_name(sec, sec.addr + size * k)
                    if n is None and sect == "__pointers":
                        # a local pointer: rank it by the symbol it holds
                        held = int.from_bytes(o.m.read(sec.addr + 4 * k, 4), "little")
                        name, off = o.nearest(held)
                        n = name if name is not None and not off else None
                    if n is not None:
                        rank.setdefault((sect, n), k)
    out = list(lines)
    for sect, suffix in (("__jump_table", "$stub"), ("__pointers", "$non_lazy_ptr")):
        blocks = []
        for i, l in enumerate(lines):
            lab = LABEL.match(l)
            if lab and lab.group(1).endswith(suffix) and i + 2 < len(lines):
                m = re.match(r"^\s*\.indirect_symbol\s+(\S+)", lines[i + 1])
                if m and (sect, m.group(1)) in rank:
                    blocks.append((i, m.group(1)))
        order = sorted(blocks, key=lambda b: rank[(sect, b[1])])
        text = {i: lines[i:i + 3] for i, _ in blocks}
        for (i, _), (j, _) in zip(blocks, order):
            out[i:i + 3] = text[j]
    return out


def main(argv):
    nb = None
    if len(argv) > 2 and argv[1] == "--names":
        nbpath = argv[2]
        argv = argv[:1] + argv[3:]
    else:
        nbpath = None
    src, orig, dst = argv[1:4]
    names = argv[4:]
    if len(names) == 1 and names[0].startswith("@"):
        names = [l.strip().rstrip(":") for l in open(names[0][1:]) if l.strip()]
    o = Original(orig)
    nb = Names(nbpath, o) if nbpath else None
    lines = open(src, encoding="latin1", newline="").read().split("\n")
    before = refcount(lines)
    fb = Fallback(o, File(lines), nb)
    done = 0
    for n in names:
        if n not in fb.f.labels:
            continue
        try:
            fb.apply(n)
            done += 1
        except Skip as e:
            print("asmfallback: %s: left compiled (%s)" % (n, e))
    out = prune(fb.f.lines + fb.extra, before) if done else fb.f.lines + fb.extra
    if done:
        out = data_order(jumptable_order(literal_order(except_order(cstring_order(eh_order(indirect_order(lcomm_order(out, o), o), o), o), o), o), o), o)
    open(dst, "w", encoding="latin1", newline="").write("\n".join(out) + "\n")
    print("asmfallback: %s: %d function(s) from the original" % (os.path.basename(src), done))


if __name__ == "__main__":
    main(sys.argv)
