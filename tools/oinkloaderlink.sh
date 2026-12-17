#!/bin/bash
# Link the __OINK loader program from src/oink (Csu-58 crt1.o made with
# ld -r -keep_private_externs, then loader.c and des.c) as an executable at
# the default base, and compare its sections with the loader in __OINK,
# which sits 0x28ca000 higher (tools/oinkextract.py writes build/oink/oink.bin).
# Usage (Git Bash): tools/oinkloaderlink.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
W="$(echo "$ROOT" | sed -E 's#^(/mnt)?/([a-zA-Z])/#/mnt/\L\2/#')"
L="$ROOT/build/oink/llink"
rm -rf "$L"; mkdir -p "$L"
export OINK_TARGET=build/oink/loader.macho
${PYTHON:-python} -I "$ROOT/tools/oinkloader.py" > /dev/null
for rel in csu/start.s csu/crt.c csu/dyld.s loader/loader.c loader/des.c; do
  "$ROOT/tools/oinkcc.sh" "$rel" > /dev/null || { echo "compile failed: $rel"; exit 1; }
  cp "$ROOT/build/oink/obj/${rel%.*}.o" "$L/$(echo "${rel%.*}" | tr / _).o"
done
cat > "$L/link.sh" <<EOS
#!/bin/bash
SDK=/opt/sdk/MacOSX10.4u.sdk
cp "$W/toolchain/bin/ld-classic" /tmp/ld-classic && chmod +x /tmp/ld-classic
cd "$W/build/oink/llink"
/tmp/ld-classic -arch i386 -r -keep_private_externs csu_start.o csu_crt.o csu_dyld.o -o crt1.o
/tmp/ld-classic -arch i386 -dynamic -macosx_version_min 10.4 -syslibroot \$SDK \\
  crt1.o loader_loader.o loader_des.o -lSystem -o loader 2> ld.err
echo "ld exit \$?"
EOS
MSYS_NO_PATHCONV=1 wsl -d prey-decomp -u root -- bash "$W/build/oink/llink/link.sh" </dev/null
head -5 "$L/ld.err"
${PYTHON:-python} -I - "$L/loader" "$ROOT/build/oink/oink.bin" <<'EOP'
import sys
sys.path.insert(0, "tools")
from macho import MachO
SLIDE, VM = 0x28ca000, 0x28cb000
m = MachO(sys.argv[1]); d = open(sys.argv[1], "rb").read(); seg = open(sys.argv[2], "rb").read()
for s in m.sections:
    if s.size == 0 or s.offset == 0:
        continue
    o = s.addr + SLIDE - VM
    n = sum(1 for a, b in zip(d[s.offset:s.offset + s.size], seg[o:o + s.size]) if a != b)
    print("%-9s%-16s %#x size %#x differing %d" % (s.segname, s.sectname, s.addr, s.size, n))
EOP
