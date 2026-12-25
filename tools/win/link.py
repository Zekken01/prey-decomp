"""Link the game library from the objects cc.py made.

Usage: python tools/win/link.py <objects of 2005game> <objects of 2005idlib> <output .dll>
"""
import os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc

# Release settings of 2005game.vcproj; /OPT:WIN98 is the linker's default and gives the 4 KB file alignment
FLAGS = ("/NOLOGO /DLL /INCREMENTAL:NO /DEBUG /SUBSYSTEM:WINDOWS /STACK:4194304 /LARGEADDRESSAWARE /OPT:REF /OPT:ICF "
         "/MACHINE:I386 /fixed:no").split()
PDB_PATH = "/PDBALTPATH:d:\\Prey_PC_Japanese\\SourceCode\\Game\\ReleaseDLL\\gamex86.pdb"  # as the original records it
LIBS = "odbc32.lib odbccp32.lib".split()
IDE_LIBS = "kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib".split()


def main():
    game, idlib, out = map(os.path.abspath, sys.argv[1:4])
    root = os.path.join(cc.REPO, "src", "game")
    cl, env = cc.environment("sp1")
    binaries = os.path.dirname(cl)
    obj = lambda d, f: os.path.join(d, f.replace("/", "__")[:-4] + ".obj")
    lib = os.path.join(os.path.dirname(out), "idLib.lib")
    os.makedirs(os.path.dirname(out), exist_ok=True)

    def tool(name, args):
        rsp = os.path.join(os.path.dirname(out), name + ".rsp")
        open(rsp, "w").write("\n".join('"%s"' % a for a in args))
        r = subprocess.run([os.path.join(binaries, name + ".exe"), "@" + rsp], env=env, cwd=root, capture_output=True, text=True, errors="replace")
        print("\n".join(l for l in r.stdout.splitlines() if "LNK4099" not in l and l.strip())[-3000:])
        if r.returncode:
            sys.exit(r.returncode)
    tool("lib", ["/NOLOGO", "/OUT:" + lib] + [obj(idlib, f[0]) for f in cc.project(os.path.join(root, "2005idlib.vcproj"))[1]])
    base = out[:-4]
    tool("link", FLAGS + ["/OUT:" + out, "/DEF:game\\game.def", "/PDB:" + base + ".pdb", PDB_PATH, "/MAP:" + base + ".map", "/IMPLIB:" + base + ".lib",
                          "/MANIFEST", "/MANIFESTFILE:" + out + ".intermediate.manifest"]
         + LIBS + [lib] + IDE_LIBS + [obj(game, f[0]) for f in cc.project(os.path.join(root, "2005game.vcproj"))[1]])


if __name__ == "__main__":
    main()
