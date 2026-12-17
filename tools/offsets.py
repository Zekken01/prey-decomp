"""Print data member offsets of a class as the Mac compiler lays it out.

Usage: python tools/offsets.py [--engine] <header under src/game> <Class> [Class...]

--engine compiles with the engine defines and flags (no GAME_DLL).

Parses member declarations from the class body (rough, single-line only),
writes a probe .cpp that stores offsetof() of each into a global, compiles it
with the project compiler and flags in WSL, and reads the values back from the
assembly. Access specifiers are defeated with #define private/protected public.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src", "game")
OUT = os.path.join(ROOT, "build", "probe")


def wsl_path(p):
    """WSL view of a Windows path: F:\\a b -> /mnt/f/a b."""
    p = os.path.abspath(p).replace("\\", "/")
    return "/mnt/" + p[0].lower() + p[2:] if p[1:2] == ":" else p

DECL = re.compile(r"^\s*(?:mutable\s+)?(?!return|typedef|friend|using|static|virtual|enum|class|struct|public|private|protected)"
                  r"[A-Za-z_][\w:<>, \*&]*?[\s\*&]+(\**[A-Za-z_]\w*)\s*(\[[^\]]*\])*\s*(,\s*\**[A-Za-z_]\w*\s*(\[[^\]]*\])*\s*)*;")


def members(header, cls):
    text = open(os.path.join(SRC, header), encoding="latin1").read()
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    m = re.search(r"\n(?:typedef\s+)?(class|struct)\s+" + re.escape(cls) + r"\b[^;{]*\{", text)
    if not m:
        sys.exit(f"class {cls} not found in {header}")
    i, depth = m.end(), 1
    body_start = i
    while depth:
        c = text[i]
        depth += (c == "{") - (c == "}")
        i += 1
    body = text[body_start:i - 1]
    out, depth = [], 0
    for line in body.split("\n"):
        line = re.sub(r"//.*", "", line)
        if depth == 0 and "(" not in line:
            dm = DECL.match(line)
            if dm:
                decl = line.strip().rstrip(";")
                names = re.findall(r"(?:^|,)\s*[^,]*?([A-Za-z_]\w*)\s*(?:\[[^\]]*\])*\s*$", decl)
                for part in decl.split(","):
                    nm = re.search(r"([A-Za-z_]\w*)\s*(?:\[[^\]]*\])*\s*$", part)
                    if nm and nm.group(1) not in out:
                        out.append(nm.group(1))
        depth += line.count("{") - line.count("}")
    return out


def main(header, classes, skip=()):
    os.makedirs(OUT, exist_ok=True)
    rows = []
    lines = ["#define private public", "#define protected public", '#include "../idlib/precompiled.h"']
    if not header.startswith("idLib/") and "Game_local.h" not in header:
        if ENGINE:
            lines.append("#define private public")
        for pre in PRE:
            lines.append('#include "' + pre + '"')
        lines.append('#include "' + header.replace("\\", "/") + '"')
    for cls in classes:
        for mem in members(header, cls):
            if (cls, mem) in skip:
                continue
            sym = f"o_{cls}_{mem}"
            rows.append((cls, mem, sym))
            lines.append(f"extern const int {sym} = (int)(size_t)&(({cls}*)0)->{mem};")
        lines.append(f"extern const int s_{cls} = sizeof({cls});")
    src = os.path.join(SRC, "_probe.cpp")
    open(src, "w").write("\n".join(lines) + "\n")
    try:
        wsl_src = "_probe.cpp"
        flags = open(os.path.join(ROOT, "tools", "flags_engine.txt" if ENGINE else "flags.txt")).read().split()
        defs = "-DMACOS_X -D__DOOM_DLL__ -DID_ENABLE_CURL=1 -DHUMANHEAD -DNDEBUG" if ENGINE else "-DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG"
        cmd = ["wsl", "-d", "prey-decomp", "-u", "root", "--", "bash", "-c",
               f"cd '{wsl_path(SRC)}' && ../../toolchain/cc.sh _probe.cpp ../../build/probe/probe.s "
               f"{defs} -I game "
               f"-I /opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers " + " ".join(flags)]
        p = subprocess.run(cmd, capture_output=True, text=True)
    finally:
        os.remove(src)
    asm = os.path.join(OUT, "probe.s")
    if p.returncode or not os.path.exists(asm):
        bad = set(re.findall(r"'class (\w+)' has no member named '(\w+)'", p.stderr))
        bad |= set((c, m) for m, c in re.findall(r"'(\w+)' is not a member of '(\w+)'", p.stderr))
        if bad and not bad <= set(skip):
            return main(header, classes, tuple(skip) + tuple(bad))
        sys.exit("\n".join(l for l in (p.stdout + p.stderr).splitlines() if "error" in l)[-3000:])
    vals = {}
    cur = None
    for ln in open(asm):
        m = re.match(r"^_?(\w+):", ln)
        if m:
            cur = m.group(1)
            continue
        m = re.match(r"\s*\.long\s+(-?\d+)", ln)
        if m and cur:
            vals[cur] = int(m.group(1))
            cur = None
    for cls, mem, sym in rows:
        v = vals.get(sym)
        print(f"{cls:20} {('0x%x' % v) if v is not None else '?':>10}  {mem}")
    for cls in classes:
        v = vals.get(f"s_{cls}")
        print(f"{cls:20} sizeof {('0x%x' % v) if v is not None else '?'}")


ENGINE = False
PRE = []  # --pre a.h,b.h: headers to include before <header>

if __name__ == "__main__":
    if "--engine" in sys.argv:
        sys.argv.remove("--engine")
        ENGINE = True
    if "--pre" in sys.argv:
        i = sys.argv.index("--pre")
        PRE = sys.argv[i + 1].split(",")
        del sys.argv[i:i + 2]
    main(sys.argv[1], sys.argv[2:])
