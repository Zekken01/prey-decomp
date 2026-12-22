"""Rewrite Apple GCC assembly so LLVM's assembler encodes it as Apple's cctools `as` did.

Usage: python tools/asfix.py <in.s> <out.s>

Fixes:
  - x87 integer ops without a size suffix (fistp, fist, fild): old GNU as took
    them as 16-bit; LLVM requires the `s` suffix.
  - ALU ops with a symbolic immediate and %eax as destination: cctools `as`
    used the short %eax form (opcode 05/0d/15/1d/25/2d/35/3d/a9 + imm32);
    LLVM uses the generic 81 /r form, one byte longer. Emitted as .byte/.long
    so the relocation stays the same.
  - `test` and `xchg` between two registers: either operand can go in either
    ModRM field, and cctools `as` picks the opposite one from LLVM's. Writing
    the operands the other way round gives the original encoding.
"""
import re
import sys

X87_NOSUFFIX = re.compile(r"^(\t)(fistp|fist|fild)(\t)(?!%)", re.M)

EAX_SHORT = {"addl": 0x05, "orl": 0x0D, "adcl": 0x15, "sbbl": 0x1D, "andl": 0x25,
             "subl": 0x2D, "xorl": 0x35, "cmpl": 0x3D, "testl": 0xA9}
NUMERIC = re.compile(r"^-?(0x[0-9a-fA-F]+|[0-9]+)$")
EAX_IMM = re.compile(r"^\t(addl|orl|adcl|sbbl|andl|subl|xorl|cmpl|testl)\t\$(.+), ?%eax[ \t]*$", re.M)


def _eax(m):
    expr = m.group(2).strip()
    if NUMERIC.match(expr):
        return m.group(0)
    return f"\t.byte 0x{EAX_SHORT[m.group(1)]:02x}\n\t.long {expr}"


RR = re.compile(r"^([ \t]*)(test|xchg)([bwl]?)([ \t]+)(%\w+),[ \t]*(%\w+)[ \t]*$", re.M)
REGS = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]
ZERO_ESP = re.compile(r"^[ \t]*movl[ \t]+%(e[a-d]x|e[sd]i|ebp),[ \t]*0\(%esp\)", re.M)
STABS = re.compile(r"^[ \t]*\.stabs[ \t].*\n", re.M)


def fix(text):
    # hand-written assembly (Csu-58's start.s) carries .stabs debug lines,
    # which LLVM's assembler rejects; they put nothing in the code
    text = STABS.sub("", text)
    # old Apple as took "jmpl %eax" for an indirect jump
    text = re.sub(r"^([ \t]*)jmpl([ \t]+)%(e[a-ds][xpi])", r"\1jmp\2*%\3", text, flags=re.M)
    # the old assembler kept an explicit 0(%esp) as an 8-bit displacement
    text = ZERO_ESP.sub(lambda m: "\t.byte 0x89, 0x%02x, 0x24, 0x00" % (0x44 | REGS.index(m.group(1)) << 3), text)
    text = RR.sub(r"\1\2\3\4\6, \5", text)
    text = X87_NOSUFFIX.sub(r"\1\2s\3", text)
    text = EAX_IMM.sub(_eax, text)
    return text


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    t = open(sys.argv[1], encoding="latin1").read()
    open(sys.argv[2], "w", encoding="latin1", newline="\n").write(fix(t))
