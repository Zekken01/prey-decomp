"""Link the client or the dedicated server from the objects ccengine.py and cc.py made.

Usage: python tools/win/linkeng.py <client|server> <engine objects> <idLib objects> <output .exe> [original to compare with]
"""
import os, re, shutil, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc, ccengine, fold, mfc

FLAGS = "/NOLOGO /INCREMENTAL:NO /DEBUG /SUBSYSTEM:WINDOWS /STACK:4194304 /OPT:REF /OPT:ICF /MACHINE:I386 /fixed:no".split()
PDB_PATH = {"client": "c:\\code\\prey\\ReleaseDLL\\PREY.pdb", "server": "c:\\code\\prey\\DedicatedReleaseDLL\\PREYded.pdb"}
LIBS = {"server": "winmm.lib opengl32.lib wsock32.lib".split(),
        "client": "winmm.lib opengl32.lib glu32.lib wsock32.lib".split()}
IDE_LIBS = "kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib".split()
LAST_LIBS = {"server": "dinput.lib dsound.lib dxguid.lib lgLcd.lib".split(),
             "client": "nafxcw.lib dinput.lib dsound.lib dxguid.lib lgLcd.lib".split()}


# When the originals were linked, and the identifiers of their .pdb files
STAMPS = {"client": (0x47437C7A, bytes.fromhex("d2151eeb7dbe894483a717102354453d") + struct.pack("<I", 1), 0x59CEC),
          "server": (0x47437D8A, bytes.fromhex("42bcf8323900cf488f5684b841f562cb") + struct.pack("<I", 1), 0x3FF32)}


def tool_id(path, tool, build):
    """Name the tool that made the objects in a file; the linker counts them in the header of the program."""
    d = open(path, "rb").read()
    d = re.sub(rb"@comp\.id.{4}", lambda m: b"@comp.id" + struct.pack("<HH", build, tool), d, flags=re.S)
    open(path, "wb").write(d)


def header(d, size):
    """Two things in the headers that no input to the linker gives.

    The linker makes room for the addresses in functions it folds away later. fold.py has removed most of those, so the
    relocations end with less empty room than in the original: size is the original's. And the two objects without a tool
    number stand in another place of the list of tools."""
    pe = struct.unpack_from("<I", d, 60)[0]
    end = d.index(b"Rich")
    key, = struct.unpack_from("<I", d, end + 4)
    tools = [struct.unpack_from("<2I", d, at) for at in range(0x90, end, 8)]
    none = [t for t in tools if t[0] == key]
    if none:
        tools.remove(none[0])
        tools.insert(len(tools) - 1, none[0])
        d[0x90:end] = b"".join(struct.pack("<2I", *t) for t in tools)
    count, optional = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    last = pe + 24 + optional + 40 * (count - 1)
    assert d[last:last + 6] == b".reloc"
    was, start, raw, at = struct.unpack_from("<4I", d, last + 8)
    new = size + 0xFFF & ~0xFFF
    if was < size:
        struct.pack_into("<4I", d, last + 8, size, start, new, at)
        d += bytes(at + new - len(d))
        struct.pack_into("<I", d, pe + 32, struct.unpack_from("<I", d, pe + 32)[0] + new - raw)
        struct.pack_into("<I", d, pe + 80, start + new)


def stamp(path, time, pdb, relocations):
    """Set the link time and the .pdb identifier to the original's, then the checksum."""
    d = bytearray(open(path, "rb").read())
    pe = struct.unpack_from("<I", d, 60)[0]
    header(d, relocations)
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


def loaded(output):
    """The libraries' members the linker took, in order: [(library, member, place in the library, pass, symbol)].

    Of the libraries that only name functions of a .dll, the place in the library is None."""
    libraries, seen, found, library, symbol, searched, turn = {}, set(), [], None, "", set(), 1
    for l in output.splitlines():
        m = re.match(r"\s+(Searching|Found|Loaded) (.*)", l)
        if not m:
            continue
        if m[1] == "Searching":
            library = m[2].rstrip(":")
            if library in searched:
                turn, searched = turn + 1, set()
            searched.add(library)
        elif m[1] == "Found":
            symbol = m[2].rsplit(" (", 1)[1].rstrip(")") if m[2].endswith(")") else m[2].split(" ")[0]
        else:
            member = m[2][m[2].index("(") + 1:-1].split("\\")[-1]
            if (library, member) in seen:
                continue
            seen.add((library, member))
            if member.lower().endswith((".dll", ".drv")):
                found.append((library, member, None, turn, symbol))
                continue
            if library not in libraries:
                libraries[library] = mfc.members(library)
            places = [i for i, (n, d) in enumerate(libraries[library]) if n == member]
            if len(places) > 1:
                places = [i for i in places if symbol.encode("latin1") in libraries[library][i][1]]
            found.append((library, member, places[0], turn, symbol))
    return libraries, found


def directed(arguments, output, common, choices, folder, tool):
    """The linker's arguments with objects and libraries in which fold.py has directed the references.

    New names change the order in which the linker takes members from a library, and with it the order of the code. So
    every member gets a library of its own, in the recorded order, and the first object asks for all of the first pass.
    common: the variables without a section, in the order the undirected link gives them.
    """
    libraries, members = loaded(output)
    searched = list(dict.fromkeys(m[0].lower() for m in members))
    named = {os.path.basename(a).lower() for a in arguments}
    imports = {m[0].lower(): m[0] for m in members if m[2] is None and os.path.basename(m[0]).lower() not in named}
    members = [m for m in members if m[2] is not None]
    members = [m for m in members if os.path.basename(m[0]).lower() != "dinput.lib"]  # it has imports too and nothing to direct
    label = lambda m: "%s:%s" % (os.path.basename(m[0])[:-4], m[1])
    for one, other in fold.read_takes(choices):
        m = [m for m in members if label(m) == one][0]
        members.remove(m)
        members.insert([label(x) for x in members].index(other), m)
    objects = [a for a in arguments if a.lower().endswith(".obj")]
    modules = [(os.path.basename(a), open(a, "rb").read()) for a in objects]
    modules += [(label(m), libraries[m[0]][m[2]][1]) for m in members]
    moves, moved = fold.read_moves(choices), {}
    not_found = []
    for i, (module, d) in enumerate(modules):
        if module in moves:
            d, m = fold.move(d, module, moves[module])
            modules[i], moved[i] = (module, d), d
            not_found += m
    wanted = []
    for m in members:
        if m[3] == 1:
            name = m[4]
            if name in common:  # known already, so it does not fetch the member: ask for something the member defines
                name = [n for n, val, sec, cls, _ in fold.Object("", libraries[m[0]][m[2]][1]).symbols.values() if cls == 2 and sec > 0][0]
            wanted.append(name)
    changed, missing = fold.steer(modules, fold.read_list(choices), wanted, common)
    changed, missing = {**moved, **changed}, missing + not_found
    for module, name in missing[:20]:
        print("not found:", module, name)
    files, single = {}, {}
    for i, (module, d) in enumerate(modules):
        name = os.path.basename(objects[i]) if i < len(objects) else "%04d_%s.obj" % (i, re.sub(r"\W", "_", module))
        path = os.path.join(folder, name)
        d = changed.get(i, d)
        if i < len(objects):
            files[objects[i]] = path
            open(path, "wb").write(d)
        else:
            path = path[:-4] + ".lib"
            fold.library(path, name, d)
            single.setdefault(members[i - len(objects)][0].lower(), []).append(path)
    out = []
    for a in arguments:
        key = [k for k in single if a.lower().endswith(".lib") and os.path.basename(k) == os.path.basename(a.lower())]
        if a in files:
            out.append(files[a])
        else:
            out += single.pop(key[0]) if key else []
            out.append(a)
    # what the objects themselves ask for comes after everything on the command line
    at = out.index(files[objects[0]])
    rest = [p for k in searched for p in single.get(k, []) + ([imports[k]] if k in imports else [])]
    return out[:at] + rest + out[at:]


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
    # the originals were made by older tools; which of them made which is a guess, their numbers are not
    for f, number in (("stubs", (28, 9178)), ("eaxguid", (11, 8168)), ("dxguid", (29, 9178)), ("lglcd", (10, 8966)),
                      ("dilib_keyboard", (28, 9178)), ("dilib_mouse2", (28, 9178))):
        tool_id(os.path.join(work, f + ".obj"), *number)
    for f, parts in (("dinput", ["dilib_keyboard.asm", "dilib_mouse2.asm"]), ("dsound", [])):
        imp = os.path.join(work, f + "_import.lib")
        tool("lib", ["/NOLOGO", "/MACHINE:X86", "/DEF:" + os.path.join(lib, f + ".def"), "/OUT:" + imp, made("stubs.c")])
        d = open(imp, "rb").read()
        open(imp, "wb").write(d.replace(b"@comp.id" + struct.pack("<HH", 50727, 123), b"@comp.id" + struct.pack("<HH", 9210, 25)))
        tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, f + ".lib"), imp] + [made(p) for p in parts])
    tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, "dxguid.lib"), made("dxguid.asm")])
    tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, "eaxguid.lib"), made("eaxguid.c")])
    tool("lib", ["/NOLOGO", "/OUT:" + os.path.join(work, "lgLcd.lib"), made("lglcd.asm")])
    objects = [obj(f) for f in files if not f.startswith("curl/")]
    # the originals' headers count two objects that do not name the tool that made them; nothing else is known of them
    nameless = []
    for i in range(2):
        nameless.append(os.path.join(work, "unknown%d.obj" % i))
        with open(nameless[-1], "wb") as f:
            f.write(struct.pack("<HHIIIHH", 0x14C, 0, 0, 20, 0, 0, 0) + struct.pack("<I", 4))
    # the client's header counts two C++ files more, which left no code, no data and no imports: their names are not known
    for i in range(2 if which == "client" else 0):
        source = os.path.join(work, "unknown%d.cpp" % (i + 2))
        open(source, "w").close()
        objects.append(source[:-4] + ".obj")
        subprocess.run([cl, "/nologo", "/c", "/O2", "/MT", "/Fo" + objects[-1], source], env=env, check=True, capture_output=True)
    base = out[:-4]
    extra = os.environ.get("LINK_EXTRA", "").split()
    res = os.path.join(work, "doom.res")
    subprocess.run([os.path.join(binaries, "rc.exe"), "/l", "0x409", "/d", "NDEBUG", "/fo", res, "doom.rc"], env=env,
                   cwd=os.path.join(root, "sys", "win32", "rc"), check=True, capture_output=True)
    arguments = (FLAGS + ["/OUT:" + out, "/PDB:" + base + ".pdb", "/PDBALTPATH:" + PDB_PATH[which], "/MAP:" + base + ".map",
                          "/MANIFEST", "/MANIFESTFILE:" + out + ".intermediate.manifest"] + (["/LARGEADDRESSAWARE"] if which == "client" else []) + extra
                 + LIBS[which] + [ids, "iphlpapi.lib", "version.lib", "eaxguid.lib"] + IDE_LIBS + [curl] + LAST_LIBS[which] + objects + [res] + nameless)
    choices = os.path.join(cc.REPO, "config", "win", "fold_%s.txt" % which)
    if os.path.exists(choices) and "NOFOLD" not in os.environ:
        rsp = os.path.join(work, "first.rsp")
        with open(rsp, "w") as f:
            f.write("\n".join('"%s"' % a for a in arguments + ["/VERBOSE"]))
        r = subprocess.run([os.path.join(binaries, "link.exe"), "@" + rsp], env=env, cwd=root, capture_output=True, text=True, errors="replace")
        folder = os.path.join(work, "fold")
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder)
        with open(base + ".map", encoding="latin1") as f:
            common = [l.split()[1] for l in f if l.rstrip().endswith("<common>")]
        arguments = directed(arguments, r.stdout, common, choices, folder, tool)
    code = tool("link", arguments)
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
