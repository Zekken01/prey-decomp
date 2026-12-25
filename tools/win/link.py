"""Link the game library from the objects cc.py made.

Usage: python tools/win/link.py <objects of 2005game> <objects of 2005idlib> <output .dll> [original to compare with]
"""
import os, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc

# Release settings of 2005game.vcproj; /OPT:WIN98 is the linker's default and gives the 4 KB file alignment
FLAGS = ("/NOLOGO /DLL /INCREMENTAL:NO /DEBUG /SUBSYSTEM:WINDOWS /STACK:4194304 /LARGEADDRESSAWARE /OPT:REF /OPT:ICF "
         "/MACHINE:I386 /fixed:no").split()
PDB_PATH = "/PDBALTPATH:d:\\Prey_PC_Japanese\\SourceCode\\Game\\ReleaseDLL\\gamex86.pdb"  # as the original records it
LIBS = "odbc32.lib odbccp32.lib".split()
IDE_LIBS = "kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib".split()


# What a link records about itself: when it ran, and the identifier of its .pdb
LINK_TIME, EXPORT_TIME = 0x46F1E26C, 0x46F1E26B  # 20 Sep 2007, 03:01 UTC; the import libraries' part is a second older
PDB_ID = bytes.fromhex("9b80eb060ba7c64f82a00e24b09f20c8") + struct.pack("<I", 1)


def stamp(path):
    """Set the link times and the .pdb identifier to the original's, then the checksum."""
    d = bytearray(open(path, "rb").read())
    pe = struct.unpack_from("<I", d, 60)[0]
    count, = struct.unpack_from("<H", d, pe + 6)
    sections = [struct.unpack_from("<8s4I", d, pe + 248 + 40 * i) for i in range(count)]
    offset = lambda rva: next(rva - v + raw for _, size, v, rawsize, raw in sections if v <= rva < v + rawsize)
    struct.pack_into("<I", d, pe + 8, LINK_TIME)
    export, _, = struct.unpack_from("<2I", d, pe + 120)
    struct.pack_into("<I", d, offset(export) + 4, EXPORT_TIME)
    debug, size = struct.unpack_from("<2I", d, pe + 120 + 6 * 8)
    for at in range(offset(debug), offset(debug) + size, 28):
        struct.pack_into("<I", d, at + 4, LINK_TIME)
        where, = struct.unpack_from("<I", d, at + 24)
        if d[where:where + 4] == b"RSDS":
            d[where + 4:where + 24] = PDB_ID
    struct.pack_into("<I", d, pe + 88, 0)
    total = sum(struct.unpack("<%dH" % (len(d) // 2), d))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    struct.pack_into("<I", d, pe + 88, total + len(d))
    open(path, "wb").write(d)


def main():
    game, idlib, out = map(os.path.abspath, sys.argv[1:4])
    root = os.path.join(cc.REPO, "src", "game")
    cl, env = cc.environment("sp1")
    env["_MSPDBSRV_ENDPOINT_"] = "preydecomp%d" % os.getpid()  # a .pdb server of our own: a shared one can hang
    binaries = os.path.dirname(cl)
    obj = lambda d, f: os.path.join(d, f.replace("/", "__")[:-4] + ".obj")
    lib = os.path.join(os.path.dirname(out), "idLib.lib")
    os.makedirs(os.path.dirname(out), exist_ok=True)

    def tool(name, args):  # in the folder of the sources, which the .def file is relative to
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
    tool("mt", ["/nologo", "/manifest", out + ".intermediate.manifest", "/outputresource:" + out + ";#2"])
    stamp(out)
    if len(sys.argv) > 4:
        same = open(out, "rb").read() == open(sys.argv[4], "rb").read()
        print("identical to" if same else "DIFFERS from", sys.argv[4])
        sys.exit(not same)


if __name__ == "__main__":
    main()
