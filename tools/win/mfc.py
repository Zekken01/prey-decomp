"""Build the static MFC library the client was linked with.

Usage: python tools/win/mfc.py <output .lib>

Human Head linked the client with an MFC they had compiled themselves, with the first release of Visual C++ 2005: the
original names its headers in C:\\Program Files\\Microsoft Visual Studio 8, and filecore.cpp without a folder.

Microsoft's own library of that release was compiled from the same source, so its objects are used, with the paths in
their strings changed to the original's. The exception are the files that call FreeResource: an MFC header makes that a
function that does nothing, which the compiler does not see with a precompiled header and debug information, as in
Microsoft's build. Human Head's was made without debug information. Those files are compiled here. The source at hand is Service
Pack 1's, so the few places it changed in them are put back first.
"""
import concurrent.futures as cf, os, re, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cc

COMPILED = ["wincore", "bartool", "dlgcore", "occmgr", "thrdcore"]
ORIGINAL_INCLUDE = "C:\\Program Files\\Microsoft Visual Studio 8\\VC\\atlmfc\\include\\"
MICROSOFT = "f:\\rtm\\vctools\\vc7libs\\ship\\atlmfc\\"
FLAGS = ("/nologo /c /D_X86_ /W0 /Zc:wchar_t /Zl /EHsc /GR /GS /Gm- /O1 /GyF /MT /D_MBCS /D_AFX_DISABLE_DEPRECATED "
         "/D_AFX_NOFORCE_MANIFEST /D_ATL_NOFORCE_MANIFEST /D_CRT_NOFORCE_MANIFEST /D_ATL_ENABLE_PTM_WARNING").split()

# Where Service Pack 1's source differs from the first release's: file, new, old
FIRST_RELEASE = [
    ("dlgcore.cpp", """		if (hWnd != NULL)
		{
			pOccManager->PostCreateDialog(&occDialogInfo);
			SetOccDialogInfo(NULL);
		}
""", """		pOccManager->PostCreateDialog(&occDialogInfo);
		if (hWnd != NULL)
			SetOccDialogInfo(NULL);
"""),
    ("stdafx.h", "do { if(e) { e->Delete(); } } while (0)", "do { e->Delete(); } while (0)"),
]


def include_path(work, version="rtm"):
    """A folder with the headers whose names get into the code, renamed to where they were for the original."""
    out = os.path.join(work, "include")
    os.makedirs(out, exist_ok=True)
    for name in ("afxwin1.inl", "afxwin2.inl"):
        s = open(os.path.join(cc.MSVC, "msvc80-" + version, "atlmfc", "include", name), encoding="latin1", newline="").read()
        write(os.path.join(out, name), '#line 1 "%s"\r\n' % (ORIGINAL_INCLUDE + name).replace("\\", "\\\\") + s)
    return out


def write(path, s):
    if not os.path.exists(path) or open(path, encoding="latin1", newline="").read() != s:
        open(path, "w", encoding="latin1", newline="").write(s)


def sources(folder, work):
    """A copy of the source as it was in the first release, as far as it matters here."""
    out = os.path.join(work, "src")
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(folder):
        if f.lower().endswith((".cpp", ".h", ".inl")):
            s = open(os.path.join(folder, f), encoding="latin1", newline="").read().replace("\r\n", "\n")
            for name, new, old in FIRST_RELEASE:
                if name == f:
                    assert s.count(new) == 1, (f, new)
                    s = s.replace(new, old)
            write(os.path.join(out, f), s)
    return out


def members(path):
    """The objects of a library: [(name, contents)]."""
    d = open(path, "rb").read()
    found, at, long_names = [], 8, b""
    while at < len(d):
        name, size = d[at:at + 16].decode("latin1").strip(), int(d[at + 48:at + 58])
        data = d[at + 60:at + 60 + size]
        if name == "//":
            long_names = data
        elif name != "/":
            if name[0] == "/":
                name = long_names[int(name[1:]):].split(b"\0")[0].decode("latin1")
            found.append((name.rstrip("/").split("\\")[-1], data))
        at += 60 + size + (size & 1)
    return found


def renamed(text):
    """What a string of Microsoft's build was in the original's, or None."""
    if text.lower().startswith(MICROSOFT + "include\\"):
        return ORIGINAL_INCLUDE + text[len(MICROSOFT + "include\\"):]
    if text.lower().startswith(MICROSOFT + "src\\mfc\\"):
        return text[len(MICROSOFT + "src\\mfc\\"):]


def string_sections(d):
    """The string literals of an object: [(section number, text, index of the symbol, name of the symbol)]."""
    _, count, _, symbols, number, optional = struct.unpack_from("<HHIIIH", d)
    strings, at, found = symbols + 18 * number, 0, []
    while at < number:
        raw, value, section, _, kind, extra = struct.unpack_from("<8sIhHBB", d, symbols + 18 * at)
        if raw[:4] == b"\0\0\0\0":
            o = strings + struct.unpack_from("<I", raw, 4)[0]
            name = d[o:d.index(b"\0", o)]
        else:
            name = raw.rstrip(b"\0")
        if name.startswith(b"??_C@") and section > 0:
            size, start = struct.unpack_from("<II", d, 20 + optional + 40 * (section - 1) + 16)
            found.append((section, d[start:start + size].split(b"\0")[0].decode("latin1"), at, name))
        at += 1 + extra
    return found


def rename_strings(d, names):
    """Put the original's paths into the string literals of an object. names: {text: symbol the compiler gives it}."""
    d = bytearray(d)
    _, count, _, symbols, number, optional = struct.unpack_from("<HHIIIH", d)
    tail = bytearray()
    strings = symbols + 18 * number
    table = bytearray(d[strings:])
    for section, text, at, _ in string_sections(d):
        new = renamed(text)
        if new is None:
            continue
        data = new.encode("latin1") + b"\0"
        header = 20 + optional + 40 * (section - 1)
        struct.pack_into("<II", d, header + 16, len(data), strings + len(tail))  # file offsets before the string table moves
        tail += data
        struct.pack_into("<II", d, symbols + 18 * at, 0, len(table))
        table += names[new] + b"\0"
        # the record of the section's own symbol: size and checksum
        k = 0
        while k < number:
            _, _, s, _, kind, extra = struct.unpack_from("<8sIhHBB", d, symbols + 18 * k)
            if s == section and kind == 3 and extra:
                struct.pack_into("<I", d, symbols + 18 * (k + 1), len(data))
                struct.pack_into("<I", d, symbols + 18 * (k + 1) + 8, names[new, "sum"])
                break
            k += 1 + extra
    if not tail:
        return bytes(d)
    # the string table has to follow the symbols, so the new contents go in front of both
    head, records = d[:symbols], d[symbols:strings]
    for i in range(count):
        o = 20 + optional + 40 * i + 20
        start, = struct.unpack_from("<I", head, o)
        if start >= strings:
            struct.pack_into("<I", head, o, start - strings + symbols)
    struct.pack_into("<I", head, 8, symbols + len(tail))
    struct.pack_into("<I", table, 0, len(table))
    return bytes(head + tail + records + table)


def main():
    out = os.path.abspath(sys.argv[1])
    work = os.path.splitext(out)[0] + ".objs"
    os.makedirs(work, exist_ok=True)
    cl, env = cc.environment("rtm")
    binaries = os.path.dirname(cl)
    folder = sources(os.path.join(cc.MSVC, "msvc80-sp1", "atlmfc", "src", "mfc"), work)
    library = members(os.path.join(cc.MSVC, "msvc80-rtm", "atlmfc", "lib", "nafxcw.lib"))

    # ask the compiler what it calls the strings with the original's paths
    texts = sorted({renamed(t) for _, d in library if d[:2] == b"\x4c\x01" for _, t, _, _ in string_sections(d) if renamed(t)})
    probe = os.path.join(work, "strings.cpp")
    with open(probe, "w") as f:
        f.writelines('extern const char *const s%d = "%s";\n' % (i, t.replace("\\", "\\\\")) for i, t in enumerate(texts))
    subprocess.run([cl, "/nologo", "/c", "/O1", "/GyF", "/Fo" + probe[:-4] + ".obj", probe], env=env, check=True, capture_output=True)
    d = open(probe[:-4] + ".obj", "rb").read()
    names = {}
    _, _, _, symbols, number, _ = struct.unpack_from("<HHIIIH", d)
    for section, text, _, name in string_sections(d):
        names[text] = name
        k = 0
        while k < number:
            _, _, s, _, kind, extra = struct.unpack_from("<8sIhHBB", d, symbols + 18 * k)
            if s == section and kind == 3 and extra:
                names[text, "sum"] = struct.unpack_from("<I", d, symbols + 18 * (k + 1) + 8)[0]
                break
            k += 1 + extra

    flags = FLAGS + ["/I" + include_path(work)]
    # the precompiled header matters: without it the variables of wincore.cpp come out in another order
    write(os.path.join(folder, "header.cpp"), '#include "stdafx.h"\n')
    for n in ["header"] + COMPILED:
        use = "/Yc" if n == "header" else "/Yu"
        r = subprocess.run([cl] + flags + [use + "stdafx.h", "/Fp" + os.path.join(work, "stdafx.pch"),
                                           "/Fo" + os.path.join(work, n + ".obj"), n + ".cpp"], cwd=folder, env=env,
                           capture_output=True, text=True, errors="replace")
        if r.returncode:
            sys.exit(r.stdout)
    order = []
    for i, (n, d) in enumerate(library):
        n = n[:-4] if n.lower().endswith(".obj") else n
        p = os.path.join(work, n + ".obj") if n in COMPILED else os.path.join(work, "%03d_%s.obj" % (i, re.sub(r"\W", "_", n)))
        if n not in COMPILED:
            with open(p, "wb") as f:
                f.write(rename_strings(d, names) if d[:2] == b"\x4c\x01" else d)
        order.append(p)
    rsp = os.path.join(work, "lib.rsp")
    with open(rsp, "w") as f:
        f.write("\n".join('"%s"' % p for p in order))
    r = subprocess.run([os.path.join(binaries, "lib.exe"), "/nologo", "/ignore:4221,4006", "/out:" + out, "@" + rsp], env=env, capture_output=True, text=True)
    print("%d objects, %d compiled, %d paths" % (len(order), len(COMPILED), len(texts)), r.stdout[-600:])
    sys.exit(r.returncode)


if __name__ == "__main__":
    main()
