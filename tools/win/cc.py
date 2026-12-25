"""Compile the files of a Visual Studio 2005 project of the Prey SDK with its Release settings.

Usage: python tools/win/cc.py <source root> <project.vcproj> <output folder> [sp1|rtm] [name filter] [engine]

With "engine" as the last argument, idLib is built as the engine has it, without double-byte text.

The compilers are expected in $PREY_MSVC (default ../../toolchains next to the repository),
as msvc80-sp1 (14.00.50727.762) and, if wanted, msvc80-rtm (14.00.50727.42).
The DirectX SDK of June 2010 is taken from $DXSDK_DIR or its usual place.
"""
import concurrent.futures as cf, os, re, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MSVC = os.environ.get("PREY_MSVC") or os.path.join(os.path.dirname(REPO), "toolchains")
# The projects use /Zi. /Z7 generates the same code, and the linker makes the same choices from it, without a .pdb that
# parallel compilers would have to share. Without either, functions with aligned variables come out differently.
FLAGS = "/nologo /c /O2 /Ob2 /Oi /Ot /Oy /GF /MT /GS- /Gy /GR /EHsc /Zc:forScope /Z7 /W0".split()


def environment(version):
    root = os.path.join(MSVC, "msvc80-" + version)
    env = {k: v for k, v in os.environ.items() if k.upper() not in ("CL", "_CL_", "LINK")}
    env["PATH"] = os.path.join(root, "bin") + ";" + os.path.join(root, "PlatformSDK", "bin") + ";" + env["PATH"]
    dx = os.environ.get("DXSDK_DIR") or r"C:\Program Files (x86)\Microsoft DirectX SDK (June 2010)"
    env["INCLUDE"] = ";".join([os.path.join(root, d) for d in ("atlmfc/include", "include", "PlatformSDK/include")] + [os.path.join(dx, "Include")])
    env["LIB"] = ";".join(os.path.join(root, d) for d in ("atlmfc/lib", "lib", "PlatformSDK/lib"))
    return os.path.join(root, "bin", "cl.exe"), env


def project(path):
    """Release definitions and [(file, precompiled header mode, its name, through which header)]: 0 none, 1 create, 2 use."""
    s = open(path, encoding="latin1").read()
    conf = [c for c in re.finditer(r'<Configuration\s+Name="Release\|Win32"(.*?)</Configuration>', s, re.S)][0][1]
    # Human Head built with their own project files, which cannot have had _D3SDK: without it all of Game_local.h is in
    # the game's precompiled header, and only then are its functions in the original's order. idLib then sees MFC, which
    # shows in the original as calls to operator new[] and delete[].
    defs = [d for d in re.search(r'PreprocessorDefinitions="([^"]*)"', conf)[1].split(",") if d != "_D3SDK"]
    if "GAME_DLL" in defs:
        defs += ['BUILD_DATE="Sep 20 2007"', 'BUILD_TIME="10:59:54"']  # gamex86.dll of base/game03.pk4
    files, default = [], re.search(r'PrecompiledHeaderFile="([^"]*)"', conf)[1]
    for m in re.finditer(r'<File\s+RelativePath="([^"]*\.cpp)"\s*>(.*?)</File>', s, re.S):
        mode, pch, through = 2, default, ""
        c = re.search(r'<FileConfiguration\s+Name="Release\|Win32"(.*?)</FileConfiguration>', m[2], re.S)
        if c:
            if 'ExcludedFromBuild="true"' in c[1]:
                continue
            p = re.search(r'UsePrecompiledHeader="(\d)"', c[1])
            mode = int(p[1]) if p else mode
            p = re.search(r'PrecompiledHeaderFile="([^"]*)"', c[1])
            pch = p[1] if p else pch
            p = re.search(r'PrecompiledHeaderThrough="([^"]*)"', c[1])
            through = p[1] if p else through
        files.append((m[1].replace("\\", "/").lstrip("./"), mode, os.path.basename(pch), through))
    return defs, files


def main():
    src, proj, out = sys.argv[1:4]
    cl, env = environment(sys.argv[4] if len(sys.argv) > 4 else "sp1")
    want = sys.argv[5] if len(sys.argv) > 5 else ""
    defs, files = project(proj)
    if "engine" not in sys.argv[6:]:
        defs.append("DOUBLE_BYTE_TEXT")
    os.makedirs(out, exist_ok=True)
    out = os.path.abspath(out)
    base = [cl] + FLAGS + ["/D" + d for d in defs if d]

    def run(item):
        name, mode, pch, through = item
        pch = "/Fp" + os.path.join(out, pch)
        head = re.split(rb"#\s*pragma\s+hdrstop", open(os.path.join(src, name), "rb").read())[0]
        if mode == 2 and not through and re.sub(rb'//[^\n]*|/\*.*?\*/|#\s*include\s*"[^"\n]*precompiled\.h"|\s', b"", head, flags=re.S):
            mode = 0  # something else comes before the shared header, and /Yu would skip it
        obj = os.path.join(out, name.replace("/", "__")[:-4] + ".obj")
        r = subprocess.run(base + ([] if mode == 0 else [("/Yc" if mode == 1 else "/Yu") + through, pch]) + ["/Fo" + obj, name.replace("/", "\\")],
                           cwd=src, env=env, capture_output=True, text=True, errors="replace")
        return name, r.returncode, [l for l in (r.stdout + r.stderr).splitlines() if "error" in l][:3]
    first = [f for f in files if f[1] == 1]
    rest = [f for f in files if f[1] != 1 and want.lower() in f[0].lower()]
    results = [run(f) for f in first]
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        results += ex.map(run, rest)
    bad = [r for r in results if r[1]]
    for r in bad:
        print("FAILED", r[0], *r[2], sep="\n   ")
    print("%d files, %d failed" % (len(results), len(bad)))


if __name__ == "__main__":
    main()
