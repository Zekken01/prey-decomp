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
    defines = defines_for(which)

    def run(name):
        obj = os.path.join(out, name.replace("/", "__").rsplit(".", 1)[0] + ".obj")
        flags = CURL if name.startswith("curl/") else cc.FLAGS + ["/D" + d for d in defines] + INCLUDES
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
