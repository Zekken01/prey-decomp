"""Classify every function of an original binary by where its source can come from.

Usage:
    python tools/triage.py config/PREY  upstream/doom3/neo upstream/prey-sdk/src
    python tools/triage.py config/game  upstream/prey-sdk/src upstream/doom3/neo

Source trees are given in priority order; a function is credited to the
first tree that defines its qualified name. Matching is by name only
(`Class::Method` or a free function name), not by signature or by bytes,
so "found" means "there is source to start from", not "it matches".

Reads  <config>/symbols.txt (from split.py).
Writes <config>/triage.txt: address size section origin demangled-name
"""
import collections
import os
import re
import subprocess
import sys

CXXFILT = os.environ.get("CXXFILT", "llvm-cxxfilt")
SRC_EXT = (".cpp", ".h", ".c", ".mm", ".m", ".inl")

THIRD_PARTY = [
    ("punkbuster", re.compile(r"^_?(Pb|pb|DisablePb|EnablePb|getPbGuidAge|isPb)")),
    ("vorbis-ogg", re.compile(r"^_?(vorbis_|ogg_|oggpack|ov_|_ve_|_vp_|_vi_|_vds_|_book_|vorbis|floor[01]_|res[012]_|mapping0_|mdct_|drft_|_float32_|_ilog|_make_words|_best|bark_noise|_ogg_|_os_|ogg_page|_packetout)")),
    ("jpeg", re.compile(r"^_?(jpeg_|jinit_|jpeg|jcopy_|jdiv_|jround_|jzero_|j[cd][a-z]+_)")),
    ("runtime", re.compile(r"^(__dyld|dyld_|_cxa_atexit|_check_cxa|_get_globals|_add_routine|_run_routines|_atexit|___cxa|___i686|__start|start$|_crt|___dso)")),
    # atexit destructors for function-local and file-scope statics; compiler-generated
    ("static-dtor", re.compile(r"^___tcf_\d+$")),
    ("roq", re.compile(r"^(roq|codec|roqParam|NSBitmapImageRep)(::|$)")),
]


def demangle(names):
    """Demangle Mach-O symbol names (one leading underscore) in one batch."""
    stripped = [n[1:] if n.startswith("_") else n for n in names]
    p = subprocess.run([CXXFILT], input="\n".join(stripped), capture_output=True, text=True, check=True)
    out = p.stdout.split("\n")
    return out[:len(names)]


def qualified(dem):
    """`idStr::Append(char const*)` -> `idStr::Append`; drops params and templates args."""
    d = re.sub(r"^(non-virtual thunk to |virtual thunk to |guard variable for )", "", dem)
    depth = 0
    cut = len(d)
    for i, ch in enumerate(d):
        if ch == "<":
            depth += 1
        elif ch == ">":
            depth -= 1
        elif ch == "(" and depth == 0:
            cut = i
            break
    d = d[:cut]
    d = re.sub(r"<[^<>]*(<[^<>]*>[^<>]*)*>", "", d)
    return d.split(" ")[-1] if "operator" not in d else d[d.find("operator") - len(d.split("operator")[0].split(" ")[-1]):]


DEF_METHOD = re.compile(r"\b([A-Za-z_]\w*)\s*(?:<[^;{}()]*>)?\s*::\s*(~?[A-Za-z_]\w*|operator\s*[^\s(]+(?:\s*\(\s*\))?)\s*\(")
DEF_FREE = re.compile(r"^[A-Za-z_][\w\s\*&:<>,]*?\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:const\s*)?\{", re.M)
CLASS_DECL = re.compile(r"\b(?:class|struct)\s+([A-Za-z_]\w*)\s*(?::[^{;]*)?\{")
INLINE_METHOD = re.compile(r"^\s*(?:virtual\s+|static\s+|ID_INLINE\s+|inline\s+)*[\w\s\*&:<>,]*?\b(~?[A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:const\s*)?(?::[^{;]*)?\{", re.M)


def index_tree(root):
    """Return (set of qualified names, set of free names, set of class names)."""
    methods, free, classes = set(), set(), set()
    for dp, _dn, fns in os.walk(root):
        for fn in fns:
            if not fn.lower().endswith(SRC_EXT):
                continue
            try:
                text = open(os.path.join(dp, fn), encoding="latin1").read()
            except OSError:
                continue
            for m in DEF_METHOD.finditer(text):
                methods.add(m.group(1) + "::" + re.sub(r"\s+", "", m.group(2)))
            for m in DEF_FREE.finditer(text):
                free.add(m.group(1))
            for m in CLASS_DECL.finditer(text):
                classes.add(m.group(1))
    return methods, free, classes


def main(cfg, trees):
    rows = []
    for line in open(os.path.join(cfg, "symbols.txt")):
        if line.startswith("#"):
            continue
        addr, size, sect, name = line.split()[:4]
        rows.append((addr, int(size, 16), sect, name))
    dem = demangle([r[3] for r in rows])

    idx = [(os.path.basename(os.path.dirname(t.rstrip("/\\"))) if os.path.basename(t.rstrip("/\\")) in ("neo", "src")
            else os.path.basename(t.rstrip("/\\")), index_tree(t)) for t in trees]

    count = collections.Counter()
    size_by = collections.Counter()
    unknown_classes = collections.Counter()
    out = []
    for (addr, size, sect, raw), d in zip(rows, dem):
        q = qualified(d)
        origin = None
        if sect == "__StaticInit":
            origin = "static-init"
        if origin is None:
            for tag, rx in THIRD_PARTY:
                if rx.search(raw if tag != "roq" else q):
                    origin = tag
                    break
        if origin is None:
            cls = q.rsplit("::", 1)[0] if "::" in q else None
            for tag, (methods, free, classes) in idx:
                qn = re.sub(r"\s+", "", q)
                if qn in methods or (cls is None and q in free):
                    origin = tag
                    break
            if origin is None and cls is not None:
                # Class is declared upstream but this method is not defined out of line:
                # an inline in a header, or a compiler-generated member.
                for tag, (_m, _f, classes) in idx:
                    if cls.split("::")[-1] in classes:
                        origin = tag + "-class"
                        break
            if origin is None and raw.startswith(("-[", "+[")):
                origin = "objc"
        if origin is None:
            origin = "unknown"
            unknown_classes[q.rsplit("::", 1)[0] if "::" in q else "(free) " + q] += 1
        count[origin] += 1
        size_by[origin] += size
        out.append(f"{addr} {size:6x} {sect} {origin} {d}\n")

    with open(os.path.join(cfg, "triage.txt"), "w", newline="\n") as f:
        f.write("# address size section origin demangled-name\n")
        f.writelines(out)

    total_n, total_b = sum(count.values()), sum(size_by.values())
    print(f"{cfg}: {total_n} functions, {total_b} bytes")
    for origin, n in count.most_common():
        print(f"  {origin:22} {n:6}  {100 * n / total_n:5.1f}% funcs  {100 * size_by[origin] / total_b:5.1f}% bytes")
    print("  top unknown:", ", ".join(f"{c} ({n})" for c, n in unknown_classes.most_common(25)))


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2:])
