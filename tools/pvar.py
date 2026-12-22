"""Try many source variants of one file at once and score each against the original.

Usage: python -I tools/pvar.py engine|game <path under src/game> <symbol> <variants.py> [top]

variants.py defines either
    V(text)            returning [(name, whole new file text), ...]
or  FUNC = "<start of the function definition>" and make(body)
                       returning [(name, new body), ...]; the body runs from
                       FUNC up to the closing brace at column 0.
Text is handed over with LF line ends. The source file itself is never touched:
each variant is compiled in a scratch tree in WSL whose other files are links
to a copy of src/game kept inside the distro, about 14 at a time. Variants with
the same assembly are scored once. PVJOBS sets how many compile at a time (14). Printed per variant: functions of the file that
match, instructions of <symbol> that differ (addresses masked), and which
functions of the file gained or lost their match against the unmodified text.
MASKSP=1 in the environment also masks stack offsets, for a function whose
frame size is still wrong.
"""
import concurrent.futures as cf
import difflib
import importlib.util
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import asfix  # noqa: E402
import compare  # noqa: E402
from macho import MachO  # noqa: E402

DEFS = {"engine": "-DMACOS_X -D__DOOM_DLL__ -DID_ENABLE_CURL=1 -DHUMANHEAD -DNDEBUG",
        "game": "-DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG"}
ORIG = {"engine": "orig/PREY_i386", "game": "orig/game_i386.so"}


def wsl_path(p):
    p = p.replace("\\", "/")
    return "/mnt/" + p[0].lower() + p[2:]


def dis(path, sym):
    t = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn", "--disassemble-symbols=" + sym, path],
                       capture_output=True, text=True).stdout
    out = []
    for l in t.splitlines():
        m = re.match(r"^\s*[0-9a-f]+:\s+(.*)$", l)
        if not m or m.group(1).startswith(("nop", "xchg")):
            continue
        x = re.sub(r"\s+", " ", re.sub(r"<.*?>", "", re.sub(r"\s*##.*", "", m.group(1)))).strip()
        if x.startswith(("j", "call")):
            x = x.split()[0] + (" *" + x.split("*")[1] if "*" in x else "")
        x = re.sub(r"\$0x[0-9a-f]{3,}", "$A", x)
        x = re.sub(r"(?<![$\w-])0x[0-9a-f]+(?!\w*\()(?=$|,)", "A", x)
        if os.environ.get("MASKSP"):
            x = re.sub(r"0x[0-9a-f]+\(%esp", "S(%esp", x)
        out.append(re.sub(r"\b0x[0-9a-f]{4,}\b", "A", x))
    return out


def ndiff(a, b):
    return sum(max(j - i, l - k) for t, i, j, k, l in
               difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes() if t != "equal")


def main():
    mod, rel, sym, vf = sys.argv[1:5]
    top = int(sys.argv[5]) if len(sys.argv) > 5 else 0
    os.chdir(ROOT)
    s = importlib.util.spec_from_file_location("v", vf)
    v = importlib.util.module_from_spec(s)
    s.loader.exec_module(v)
    text = open("src/game/" + rel, encoding="latin1", newline="").read().replace("\r\n", "\n")
    if hasattr(v, "FUNC"):
        a = text.index(v.FUNC)
        b = text.index("\n}\n", a)
        vs = [(n, text[:a] + x + text[b:]) for n, x in v.make(text[a:b])]
    else:
        vs = list(v.V(text))
    seen, jobs = {text: "base"}, [("base", text)]
    for n, x in vs:
        if x in seen:
            print("%-40s same text as %s" % (n, seen[x]))
        else:
            seen[x] = n
            jobs.append((n, x))
    sd = os.environ.get("PVARDIR", "_pvar")	# separate scratch folders let two runs go side by side
    out = os.path.join(ROOT, "build", sd)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    ext = os.path.splitext(rel)[1]
    for i, (n, x) in enumerate(jobs):
        open("%s/%d%s" % (out, i, ext), "w", encoding="latin1", newline="").write(x)
    flags = "tools/flags.txt" if mod == "game" else "tools/flags_engine.txt"
    fd = "config/%s/flags_dirs.txt" % ("game" if mod == "game" else "PREY")
    if os.path.exists(fd):
        for l in open(fd):
            p = l.split()
            if len(p) == 2 and not l.startswith("#") and rel.startswith(p[0]):
                flags = p[1]
    defs = DEFS[mod]
    if rel.startswith("idLib/"):
        defs = defs.replace("-DGAME_DLL ", "")
    W = wsl_path(ROOT)
    script = r'''
W="%s"; REL="%s"; EXT="%s"
M=/opt/pvsrc; mkdir -p "$M"	# the copy formsolve.py uses; reading headers through /mnt is slow
(flock 9; rsync -a --exclude='zzfs*' "$W/src/game/" "$M/"
 python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import formsolve; formsolve.link_cases()' "$W/tools") 9> /tmp/pvsrc.lock
T=$(mktemp -d /tmp/PVXXXXXX); D=$(dirname "$REL"); cur="$T"; src="$M"
for part in $(echo "$D" | tr / ' '); do
    for e in "$src"/*; do b=$(basename "$e"); [ "$b" = "$part" ] || ln -s "$e" "$cur/$b"; done
    cur="$cur/$part"; src="$src/$part"; mkdir "$cur"
done
for e in "$src"/*; do ln -s "$e" "$cur/$(basename "$e")"; done
[ -e "$T/idlib" ] || ln -s "$M/idLib" "$T/idlib"	# sources spell it both ways
cp "$W"/build/_pvar/*"$EXT" "$cur/"
cd "$T"; export W D EXT F="%s"
one() { bash "$W/toolchain/cc.sh" -b ${CCBUILD:-5363} "$D/$1$EXT" "$W/build/_pvar/$1.s" $F 2> "$W/build/_pvar/$1.err" </dev/null; }
export -f one
seq 0 %d | xargs -P PVJOBS -I{} bash -c 'one {}'
rm -r "$T"
'''.replace("_pvar", sd).replace("PVJOBS", str(int(os.environ.get("PVJOBS") or 14))) % (W, rel, ext, defs + " -Igame -I/opt/sdk/MacOSX10.4u.sdk/System/Library/Frameworks/OpenGL.framework/Headers "
       + open(flags).read().replace("\n", " ").strip(), len(jobs) - 1)
    open(out + "/run.sh", "w", newline="\n").write(script)
    env = dict(os.environ, MSYS_NO_PATHCONV="1")
    subprocess.run(["wsl", "-d", "prey-decomp", "-u", "root", "--", "bash", W + "/build/" + sd + "/run.sh"],
                   stdin=subprocess.DEVNULL, env=env)
    syms = sym.split(",")	# several symbols: the diff column is their sum, then each one
    want = [dis(ORIG[mod], y) for y in syms]

    orig = MachO(ORIG[mod])
    compare._orig_index(orig)

    def text_of(i):
        """(normalised assembly, None) or (None, error)"""
        o = "%s/%d" % (out, i)
        # GCC writes partial output even when it reports errors
        e = [l for l in open(o + ".err", errors="replace") if "error: " in l]
        if e or not os.path.exists(o + ".s") or not os.path.getsize(o + ".s"):
            return None, (e or ["no output"])[0].strip()[-150:]
        names = {}
        return re.sub(r"\bL[A-Z]*\d+\b", lambda m: names.setdefault(m[0], "L%d" % len(names)),
                      open(o + ".s", encoding="latin1").read()), None

    def score(i):
        o = "%s/%d" % (out, i)
        t = asfix.fix(open(o + ".s", encoding="latin1").read())
        open(o + ".fixed.s", "w", encoding="latin1", newline="\n").write(t)
        subprocess.run(["clang", "--target=i386-apple-darwin8", "-c", o + ".fixed.s", "-o", o + ".o"], capture_output=True)
        rows = compare.analyse(o + ".o", orig)[2]
        d = [ndiff(w, dis(o + ".o", y)) for w, y in zip(want, syms)]
        bad = {r["name"] for r in rows if r["status"] == "DIFF"}
        return sum(r["status"] == "MATCH" for r in rows), sum(d), bad, d

    with cf.ThreadPoolExecutor(12) as ex:
        texts = list(ex.map(text_of, range(len(jobs))))
        first = {}
        for i, (t, e) in enumerate(texts):
            if t is not None:
                first.setdefault(t, i)
        done = dict(zip(first.values(), ex.map(score, first.values())))
    for i, (t, e) in enumerate(texts):
        if t is not None and first[t] != i:
            shutil.copyfile("%s/%d.o" % (out, first[t]), "%s/%d.o" % (out, i))
    res = [(None, e) if t is None else (done[first[t]], None) for t, e in texts]
    base = res[0][0]
    if base is None:
        sys.exit("the unmodified file does not compile: " + res[0][1])
    rows = []
    for (n, _), (r, e) in zip(jobs, res):
        if r is None:
            print("%-40s ERROR %s" % (n, e))
            continue
        gain = sorted(base[2] - r[2])
        lost = sorted(r[2] - base[2])
        rows.append((n != "base", -r[0], r[1], n, gain, lost, r[3]))
    rows.sort()
    for x in rows[:top + 1 if top else None]:
        print("%-40s match %d  diff %d%s%s%s" % (x[3], -x[1], x[2], " " + str(x[6]) if len(syms) > 1 else "",
              "  +" + ",".join(g[-60:] for g in x[4]) if x[4] else "", "  -" + ",".join(g[-60:] for g in x[5]) if x[5] else ""))
    print("%d variants, %d different outputs, scratch in build/%s" % (len(jobs) - 1, len(first), sd))


main()
