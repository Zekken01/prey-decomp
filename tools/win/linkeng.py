"""Link the client or the dedicated server from the objects ccengine.py and cc.py made.

Usage: python tools/win/linkeng.py <client|server> <engine objects> <idLib objects> <output .exe> [original to compare with]
"""
import os, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc, ccengine

FLAGS = "/NOLOGO /INCREMENTAL:NO /DEBUG /SUBSYSTEM:WINDOWS /STACK:4194304 /OPT:REF /OPT:ICF /MACHINE:I386 /fixed:no".split()
PDB_PATH = {"client": "c:\\code\\prey\\ReleaseDLL\\PREY.pdb", "server": "c:\\code\\prey\\DedicatedReleaseDLL\\PREYded.pdb"}
LIBS = {"server": "winmm.lib opengl32.lib wsock32.lib iphlpapi.lib version.lib".split(),
        "client": "winmm.lib opengl32.lib glu32.lib wsock32.lib iphlpapi.lib version.lib".split()}
IDE_LIBS = "kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib".split()
LAST_LIBS = {"server": "dinput.lib dsound.lib dxguid.lib lgLcd.lib".split(),
             "client": "dinput.lib dsound.lib dxguid.lib nafxcw.lib lgLcd.lib".split()}


# When the originals were linked, and the identifiers of their .pdb files
STAMPS = {"client": (0x47437C7A, bytes.fromhex("d2151eeb7dbe894483a717102354453d") + struct.pack("<I", 1)),
          "server": (0x47437D8A, bytes.fromhex("42bcf8323900cf488f5684b841f562cb") + struct.pack("<I", 1))}


def stamp(path, time, pdb):
    """Set the link time and the .pdb identifier to the original's, then the checksum."""
    d = bytearray(open(path, "rb").read())
    pe = struct.unpack_from("<I", d, 60)[0]
    struct.pack_into("<I", d, pe + 8, time)
    debug, size = struct.unpack_from("<2I", d, pe + 120 + 6 * 8)
    for at in range(debug, debug + size, 28):  # sections are aligned alike in the file and in memory
        struct.pack_into("<I", d, at + 4, time)
        where, = struct.unpack_from("<I", d, at + 24)
        if d[where:where + 4] == b"RSDS":
            d[where + 4:where + 24] = pdb
    struct.pack_into("<I", d, pe + 88, 0)
    total = sum(struct.unpack("<%dH" % (len(d) // 2), d))
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    struct.pack_into("<I", d, pe + 88, total + len(d))
    open(path, "wb").write(d)


def main():
    which = sys.argv[1]
    eng, idlib, out = map(os.path.abspath, sys.argv[2:5])
    root = os.path.join(cc.REPO, "src", "game")
    cl, env = cc.environment("sp1")
    env["_MSPDBSRV_ENDPOINT_"] = "preydecomp%d" % os.getpid()
    binaries, work = os.path.dirname(cl), os.path.dirname(out)
    # the client was linked with an MFC Human Head compiled themselves, the server with Service Pack 1's
    mfc = os.path.join(cc.REPO, "build", "win", "mfc") if which == "client" else ""
    if mfc and not os.path.exists(os.path.join(mfc, "nafxcw.lib")):
        subprocess.run([sys.executable, os.path.join(cc.REPO, "tools", "win", "mfc.py"), os.path.join(mfc, "nafxcw.lib")], check=True)
    env["LIB"] = ";".join(filter(None, (work, mfc, env["LIB"])))
    os.makedirs(work, exist_ok=True)

    def tool(name, args):
        rsp = os.path.join(work, name + ".rsp")
        with open(rsp, "w") as f:
            f.write("\n".join('"%s"' % a for a in args))
        r = subprocess.run([os.path.join(binaries, name + ".exe"), "@" + rsp], env=env, cwd=root, capture_output=True, text=True, errors="replace")
        print("\n".join(l for l in r.stdout.splitlines() if "LNK4099" not in l and "LNK4206" not in l and l.strip())[-6000:])
        return r.returncode
    obj = lambda f: os.path.join(eng, f.replace("/", "__").rsplit(".", 1)[0] + ".obj")
    files = list(ccengine.files(which))
    curl, ids = os.path.join(work, "curllib.lib"), os.path.join(work, "idLib.lib")
    tool("lib", ["/NOLOGO", "/OUT:" + curl] + [obj(f) for f in files if f.startswith("curl/")])
    tool("lib", ["/NOLOGO", "/OUT:" + ids] + [os.path.join(idlib, f[0].replace("/", "__")[:-4] + ".obj") for f in cc.project(os.path.join(root, "2005idlib.vcproj"))[1]])
    # the small libraries of others: DirectX's, Creative's and Logitech's
    lib = os.path.join(root, "mssdk", "lib")
    made = lambda f: os.path.join(work, os.path.splitext(os.path.basename(f))[0] + ".obj")
    for f in (os.path.join(lib, "stubs.c"), "openal/eaxguid.c"):
        subprocess.run([cl, "/nologo", "/c", "/O2", "/MT", "/Fo" + made(f), f], env=env, cwd=root, check=True, capture_output=True)
    for f in ("dxguid.asm", "dilib_keyboard.asm", "dilib_mouse2.asm", "../../sys/win32/lglcd/lglcd.asm"):
        subprocess.run([os.path.join(binaries, "ml.exe"), "/nologo", "/c", "/coff", "/Cp", "/Fo" + made(f), os.path.join(lib, f)],
                       env=env, cwd=root, check=True, capture_output=True)
    for f, parts in (("dinput", ["dilib_keyboard.asm", "dilib_mouse2.asm"]), ("dsound", [])):
        imp = os.path.join(work, f + "_import.lib")
        tool("lib", ["/NOLOGO", "/MACHINE:X86", "/DEF:" + os.path.join(lib, f + ".def"), "/OUT:" + imp, made("stubs.c")])
        tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, f + ".lib"), imp] + [made(p) for p in parts])
    tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, "dxguid.lib"), made("dxguid.asm")])
    tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, "eaxguid.lib"), made("eaxguid.c")])
    tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, "lgLcd.lib"), made("lglcd.asm")])
    objects = [obj(f) for f in files if not f.startswith("curl/")]
    base = out[:-4]
    extra = os.environ.get("LINK_EXTRA", "").split()
    res = os.path.join(work, "doom.res")
    subprocess.run([os.path.join(binaries, "rc.exe"), "/l", "0x409", "/d", "NDEBUG", "/fo", res, "doom.rc"], env=env,
                   cwd=os.path.join(root, "sys", "win32", "rc"), check=True, capture_output=True)
    code = tool("link", FLAGS + ["/OUT:" + out, "/PDB:" + base + ".pdb", "/PDBALTPATH:" + PDB_PATH[which], "/MAP:" + base + ".map",
                                 "/MANIFEST", "/MANIFESTFILE:" + out + ".intermediate.manifest"] + extra
                + LIBS[which] + [ids, "eaxguid.lib", curl] + IDE_LIBS + LAST_LIBS[which] + objects + [res])
    if code:
        sys.exit(code)
    tool("mt", ["/nologo", "/manifest", out + ".intermediate.manifest", "/outputresource:" + out + ";#1"])
    stamp(out, *STAMPS[which])
    if len(sys.argv) > 5:
        a, b = open(out, "rb").read(), open(sys.argv[5], "rb").read()
        print("identical to" if a == b else "DIFFERS from", sys.argv[5])
        sys.exit(a != b)


if __name__ == "__main__":
    main()
