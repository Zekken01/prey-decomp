"""Try several wordings of a piece of source and report how close each gets to the original.

Usage: python tools/win/variants.py <project: game|idlib> <file> <symbol> <address> <size> <variants.py>

variants.py defines OLD (text in the file now) and NEW (list of replacements). The source file is not changed.
"""
import concurrent.futures as cf, difflib, os, runpy, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc, check, diff


def main():
    proj, name, sym, at, size, var = sys.argv[1:7]
    root = os.path.join(cc.REPO, "src", "game")
    defs, files = cc.project(os.path.join(root, "2005%s.vcproj" % proj))
    item = [f for f in files if f[0].lower() == name.lower()][0]
    cl, env = cc.environment("sp1")
    v = runpy.run_path(var)
    text = open(os.path.join(root, name), encoding="latin1", newline="").read().replace("\r\n", "\n")
    assert text.count(v["OLD"]) == 1, "OLD must occur once"
    img = check.Image(os.path.join(cc.REPO, "orig", "gamex86_2007-09-20.dll"))
    at, size = int(at, 16), int(size)
    raw = img.read(at, size)
    out = os.path.join(cc.REPO, "build", "win", proj)
    tmp = os.path.join(cc.REPO, "build", "var")
    os.makedirs(tmp, exist_ok=True)

    def one(k):
        base = os.path.splitext(os.path.basename(name))[0]
        src = os.path.join(root, os.path.dirname(name), "_v%d_%d_%s.cpp" % (os.getpid(), k, base))
        obj = os.path.join(tmp, "%d_%d.obj" % (os.getpid(), k))
        open(src, "w", encoding="latin1", newline="").write(text.replace(v["OLD"], v["NEW"][k]))
        try:
            pch = ["/Yu", "/Fp" + os.path.join(out, item[2])] if item[1] else []
            r = subprocess.run([cl] + cc.FLAGS + ["/D" + d for d in defs if d] + pch + ["/Fo" + obj, os.path.relpath(src, root)],
                               cwd=root, env=env, capture_output=True, text=True, errors="replace")
        finally:
            os.remove(src)
        if r.returncode:
            return k, None, [l for l in r.stdout.splitlines() if "error" in l][:1]
        us = [u for u in check.load([obj]) if u.code and sym in u.name]
        if not us:
            return k, None, "no such function"
        u = us[0]
        if u.size == size and all(raw[a:b] == u.data[a:b] for a, b in check.pieces(u)):
            return k, 0, "SAME"
        f = lambda c: [t for _, t, _ in diff.listing(c, 0, {})]
        import re
        n = lambda L: [re.sub(r"0x[0-9a-f]{5,}|\b\d{6,}\b|[+-]\d+$", "@", t) for t in L if t != "int3"]
        a, b = n(f(u.data)), n(f(raw))
        same = sum(m.size for m in difflib.SequenceMatcher(None, a, b, autojunk=False).get_matching_blocks())
        return k, len(a) + len(b) - 2 * same, "size %d" % u.size
    with cf.ThreadPoolExecutor(8) as ex:
        for k, d, why in sorted(ex.map(one, range(len(v["NEW"]))), key=lambda x: (x[1] is None, x[1])):
            print(k, d, why)


if __name__ == "__main__":
    main()
