"""Compile the engine for Windows: the client or the dedicated server.

Usage: python tools/win/ccengine.py <client|server> <output folder> [name filter]

The file list is config/win/engine_files.txt. Compilers and SDKs as for cc.py.
"""
import concurrent.futures as cf, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc, mfc

INCLUDES = ["/Isound\\OggVorbis\\ogg", "/Isound\\OggVorbis\\vorbis", "/Icurl\\include", "/Icurl\\lib", "/Iopenal\\include"]
# curl is a project of its own in Doom 3's solution, with other settings (curl/lib/curllib.vcproj)
CURL = "/nologo /c /O2 /Ob1 /GF /MT /Gy /Z7 /W0 /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DCURLLIB_EXPORTS /Icurl\\include".split()
# _ENABLE_GOLD_ is one of the switches "build automation" sets in BuildDefines.h; it turns the console lock on
DEFINES = ["WIN32", "NDEBUG", "_WINDOWS", "__DOOM__", "__DOOM_DLL__", "HUMANHEAD", "_DOTNET_2005", "_ENABLE_GOLD_"]


def defines_for(which):
    """The definitions of one program, with the time of day its original was compiled at."""
    time = {"client": "18:31:35", "server": "18:36:07"}[which]
    return DEFINES + (["ID_DEDICATED"] if which == "server" else []) + ['BUILD_DATE="Nov 20 2007"', 'BUILD_TIME="%s"' % time]


def base_flags(which):
    # the client contains the names of two MFC headers, in the folder they had on the original's machine
    own = ["/I" + mfc.include_path(os.path.join(cc.REPO, "build", "win", "client_mfc"), "sp1")] if which == "client" else []
    return own + cc.FLAGS + ["/D" + d for d in defines_for(which)] + INCLUDES


# Which registers and stack slots the compiler picks depends now and then on how many names it has seen, modulo 64.
# The original's header declared other names than ours: this many more make up for them. Found by trying all 64 on
# files Human Head took over from Doom 3 without a change. Files of which our version declares other names than theirs
# have a number of their own, names=N (or names=client/server) in engine_files.txt.
HEADER_SOURCE = "idlib/precompiled.cpp"  # makes the precompiled header; its object is linked, too
HEADER_NAMES = int(os.environ.get("HEADER_NAMES", 7))


def own_names(which):
    """The files with a number of their own."""
    found = {}
    for l in open(os.path.join(cc.REPO, "config", "win", "engine_files.txt")):
        if l[0] != "#" and "names=" in l:
            n = l.split("names=")[1].split()[0].split("/")
            found[l.split()[0]] = int(n[which == "server" and len(n) > 1])
    return found


def uses_header(path):
    s = open(path, encoding="latin1").read()
    return "#pragma hdrstop" in s and "precompiled.h" in s[:s.index("#pragma hdrstop")]


def precompile(which, out, cl, env, root, names=None):
    """Make the precompiled header the way the original project did, and return the flags that use it."""
    names = HEADER_NAMES if names is None else names
    names = (names - (2 if which == "client" else 0)) % 64  # its two renamed MFC headers count, too
    pch = os.path.join(out, "engine%d.pch" % names)
    src = os.path.join(root, "idlib", "_pch%d_%d.cpp" % (os.getpid(), names))
    newest = max(os.path.getmtime(os.path.join(d, f)) for d, _, fs in os.walk(root) for f in fs if f.lower().endswith((".h", ".inl")))
    stamp, key = pch + ".flags", " ".join(base_flags(which))
    if not (os.path.exists(pch) and os.path.exists(stamp) and open(stamp).read() == key and os.path.getmtime(pch) > newest):
        with open(src, "w") as f:
            f.write('#include "precompiled.h"\n')
            f.writelines("struct _name%d;\n" % i for i in range(names))
            f.write("#pragma hdrstop\n")
        r = subprocess.run([cl] + base_flags(which) + ["/Yc", "/Fp" + pch, "/Fo" + os.path.join(out, "engine_pch.obj"), src],
                           cwd=root, env=env, capture_output=True, text=True, errors="replace")
        os.remove(src)
        if r.returncode:
            sys.exit(r.stdout)
        with open(stamp, "w") as f:
            f.write(key)
    return ["/Yu", "/Fp" + pch]


def flags_for(which, out, cl, env, root, name):
    """All flags for one file."""
    # in the client's project another file made the header: its object holds the inline functions of MFC
    if name == {"client": "tools/compilers/aas/BrushBSP.cpp"}.get(which, HEADER_SOURCE):
        return base_flags(which) + ["/Yc", "/Fp" + os.path.join(out, "header.pch")]
    names = own_names(which).get(name)
    flags = CURL if name.startswith("curl/") else base_flags(which)
    if name == HEADER_SOURCE:
        return flags + ["/Yuprecompiled.h"] + precompile(which, out, cl, env, root)[1:]
    if uses_header(os.path.join(root, name)):
        return flags + precompile(which, out, cl, env, root, names)
    if names is not None:
        h = os.path.join(out, "names%d.h" % names)
        if not os.path.exists(h):
            with open(h, "w") as f:
                f.writelines("struct _name%d;\n" % i for i in range(names))
        return flags + ["/FI" + h]
    return flags


def files(which):
    for l in open(os.path.join(cc.REPO, "config", "win", "engine_files.txt")):
        if l.strip() and l[0] != "#":
            name, where = l.split()[:2]
            if where in ("both", which):
                yield name


def main():
    which, out = sys.argv[1], os.path.abspath(sys.argv[2])
    want = sys.argv[3].lower() if len(sys.argv) > 3 else ""
    cl, env = cc.environment("sp1")
    root = os.path.join(cc.REPO, "src", "game")
    os.makedirs(out, exist_ok=True)
    todo = [f for f in files(which) if want in f.lower()]
    flags = {f: flags_for(which, out, cl, env, root, f) for f in todo}

    def run(name):
        obj = os.path.join(out, name.replace("/", "__").rsplit(".", 1)[0] + ".obj")
        r = subprocess.run([cl] + flags[name] + ["/Fo" + obj, name.replace("/", "\\")],
                           cwd=root, env=env, capture_output=True, text=True, errors="replace")
        return name, r.returncode, [l for l in (r.stdout + r.stderr).splitlines() if "error" in l][:2]
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        results = list(ex.map(run, todo))
    bad = [r for r in results if r[1]]
    for r in bad:
        print("FAILED", r[0], *r[2], sep="\n   ")
    print("%d files, %d failed" % (len(results), len(bad)))


if __name__ == "__main__":
    main()
