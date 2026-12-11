"""List the .cpp files a Visual Studio 2005 project builds in a given configuration.

Usage: python tools/srclist.py src/game/2005game.vcproj "Release|Win32" > config/game/sources.txt

Files marked ExcludedFromBuild for that configuration are left out. Paths are
written relative to the project directory with forward slashes; the case of
directory names is corrected to the case on disk.
"""
import os
import re
import sys
import xml.etree.ElementTree as ET


def fix_case(root, rel):
    cur = root
    out = []
    for part in rel.split("/"):
        names = {n.lower(): n for n in os.listdir(cur)} if os.path.isdir(cur) else {}
        part = names.get(part.lower(), part)
        out.append(part)
        cur = os.path.join(cur, part)
    return "/".join(out)


def main(proj, config):
    root = os.path.dirname(os.path.abspath(proj))
    text = open(proj, encoding="latin1").read()
    tree = ET.fromstring(text)
    for f in tree.iter("File"):
        rel = f.get("RelativePath", "").replace("\\", "/")
        if rel.startswith("./"):
            rel = rel[2:]
        if not rel.lower().endswith(".cpp"):
            continue
        excluded = False
        for fc in f.iter("FileConfiguration"):
            if fc.get("Name") == config and fc.get("ExcludedFromBuild", "").lower() == "true":
                excluded = True
        if not excluded:
            print(fix_case(root, rel))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
