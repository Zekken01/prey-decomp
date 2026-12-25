"""Compile the engine for Windows: the client or the dedicated server.

Usage: python tools/win/ccengine.py <client|server> <output folder> [name filter]

The file list is config/win/engine_files.txt. Compilers and SDKs as for cc.py.
"""
import concurrent.futures as cf, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc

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
    return cc.FLAGS + ["/D" + d for d in defines_for(which)] + INCLUDES


# The original's header declared more names than ours, and how many (modulo 64) shows in the compiler's choices:
# this many make up for them. Found by trying all 64 on files Human Head took over from Doom 3 without a change.
HEADER_PAD = int(os.environ.get("HEADER_PAD", 45))


def uses_header(path):
    s = open(path, encoding="latin1").read()
    return "#pragma hdrstop" in s and "precompiled.h" in s[:s.index("#pragma hdrstop")]


def precompile(which, out, cl, env, root):
    """Make the precompiled header the way the original project did, and return the flags that use it.

    It matters: which registers and stack slots the compiler picks depends on it now and then.
    """
    pch, src = os.path.join(out, "engine.pch"), os.path.join(root, "idlib", "_pch%d.cpp" % os.getpid())
    newest = max(os.path.getmtime(os.path.join(d, f)) for d, _, fs in os.walk(root) for f in fs if f.lower().endswith((".h", ".inl")))
    stamp = pch + ".flags"
    key = " ".join(base_flags(which) + [str(HEADER_PAD)])
    if not (os.path.exists(pch) and os.path.exists(stamp) and open(stamp).read() == key and os.path.getmtime(pch) > newest):
        with open(src, "w") as f:
            f.write('#include "precompiled.h"\n')
            f.writelines("struct _pad%d;\n" % i for i in range(HEADER_PAD))
            f.write("#pragma hdrstop\n")
        r = subprocess.run([cl] + base_flags(which) + ["/Yc", "/Fp" + pch, "/Fo" + os.path.join(out, "engine_pch.obj"), src],
                           cwd=root, env=env, capture_output=True, text=True, errors="replace")
        os.remove(src)
        if r.returncode:
            sys.exit(r.stdout)
        with open(stamp, "w") as f:
            f.write(key)
    return ["/Yu", "/Fp" + pch]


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
    header = precompile(which, out, cl, env, root)

    def run(name):
        obj = os.path.join(out, name.replace("/", "__").rsplit(".", 1)[0] + ".obj")
        flags = CURL if name.startswith("curl/") else base_flags(which)
        if uses_header(os.path.join(root, name)):
            flags = flags + header
        r = subprocess.run([cl] + flags + ["/Fo" + obj, name.replace("/", "\\")],
                           cwd=root, env=env, capture_output=True, text=True, errors="replace")
        return name, r.returncode, [l for l in (r.stdout + r.stderr).splitlines() if "error" in l][:2]
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        results = list(ex.map(run, [f for f in files(which) if want in f.lower()]))
    bad = [r for r in results if r[1]]
    for r in bad:
        print("FAILED", r[0], *r[2], sep="\n   ")
    print("%d files, %d failed" % (len(results), len(bad)))


if __name__ == "__main__":
    main()
