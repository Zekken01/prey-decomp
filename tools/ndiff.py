"""Normalized diff of one function: ours (.o) vs the original binary.
Addresses, string pointers and branch targets are masked, so only real
instruction differences remain.
Usage: python -I tools/ndiff.py <obj> <orig> <symbol> [context]"""
import re, subprocess, sys, difflib
def norm(path, sym):
    out = subprocess.run([sys.executable, "-I", "tools/fdis.py", path, sym],
                         capture_output=True, text=True).stdout
    res = []
    for l in out.splitlines():
        l = l.split(None, 1)[1] if " " in l else l
        l = re.sub(r"\s*(##|;).*$", "", l)
        l = re.sub(r"^(j[a-z]+|calll|jmp)\s+0x[0-9a-f]+", r"\1 T", l)
        l = re.sub(r"<[^>]*>", "", l)
        l = re.sub(r"\$0x[0-9a-f]{4,}", "$A", l)
        l = re.sub(r"\b0x[0-9a-f]{4,}\b", "A", l)
        res.append(l.replace("\t", " ").strip())
    return res
a = norm(sys.argv[2], sys.argv[3]); b = norm(sys.argv[1], sys.argv[3])
n = int(sys.argv[4]) if len(sys.argv) > 4 else 2
d = list(difflib.unified_diff(a, b, "orig", "ours", lineterm="", n=n))
print("\n".join(d) if d else "identical after masking")
