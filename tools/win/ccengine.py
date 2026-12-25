"""Compile the engine for Windows: the client or the dedicated server.

Usage: python tools/win/ccengine.py <client|server> <output folder> [name filter]

The file list is config/win/engine_files.txt. Compilers and SDKs as for cc.py.
"""
import concurrent.futures as cf, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc

INCLUDES = ["/Isound\\OggVorbis\\ogg", "/Isound\\OggVorbis\\vorbis", "/Icurl\\include", "/Icurl\\lib"]
DEFINES = ["WIN32", "NDEBUG", "_WINDOWS", "__DOOM__", "__DOOM_DLL__", "HUMANHEAD", "_DOTNET_2005"]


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
    defines = DEFINES + (["ID_DEDICATED"] if which == "server" else [])

    def run(name):
        obj = os.path.join(out, name.replace("/", "__").rsplit(".", 1)[0] + ".obj")
        r = subprocess.run([cl] + cc.FLAGS + ["/D" + d for d in defines] + INCLUDES + ["/Fo" + obj, name.replace("/", "\\")],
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
