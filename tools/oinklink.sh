#!/bin/bash
# Link the SecuROM bundle (the payload in the engine's __OINK segment) from
# src/oink with cctools classic ld, objects in config/oink/linkorder.txt
# order, and compare it with build/oink/payload.bundle (tools/oinkextract.py).
# Usage (Git Bash): tools/oinklink.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
W="$(echo "$ROOT" | sed -E 's#^(/mnt)?/([a-zA-Z])/#/mnt/\L\2/#')"
L="$ROOT/build/oink/link"
rm -rf "$L"; mkdir -p "$L"
: > "$L/filelist.txt"
while read -r rel; do
  [ -n "$rel" ] || continue
  "$ROOT/tools/oinkcc.sh" "$rel" > /dev/null || { echo "compile failed: $rel"; exit 1; }
  b="$ROOT/build/oink/obj/${rel%.*}"
  o="$L/$(echo "${rel%.*}" | tr / _).o"
  if [ "${OINK_AS:-classic}" = classic ]; then cp "$b.o" "$o"
  else ${PYTHON:-python} -I "$ROOT/tools/oldobj.py" "$b.o" "$o" "$b.fixed.s"; fi
  echo "$W/build/oink/link/$(basename "$o")" >> "$L/filelist.txt"
done < "$ROOT/config/oink/linkorder.txt"
cat > "$L/link.sh" <<EOS
#!/bin/bash
SDK=/opt/sdk/MacOSX10.4u.sdk
cp "$W/toolchain/bin/ld-classic" /tmp/ld-classic && chmod +x /tmp/ld-classic
cd "$W/build/oink/link"
/tmp/ld-classic -arch i386 -bundle -macosx_version_min 10.4 -syslibroot \$SDK \\
  -L\$SDK/usr/lib/gcc/i686-apple-darwin8/4.0.1 -filelist filelist.txt \\
  -framework CoreServices -framework CoreFoundation -framework Carbon \\
  -lstdc++ -lgcc_s.1 -lgcc -lSystem -exported_symbols_list "$W/config/oink/exports.txt" \\
  -o payload.bundle 2> ld.err
echo "ld exit \$?"
EOS
MSYS_NO_PATHCONV=1 wsl -d prey-decomp -u root -- bash "$W/build/oink/link/link.sh" </dev/null
[ -f "$L/payload.bundle" ] && ${PYTHON:-python} -I "$ROOT/tools/dylibstamp.py" "$L/payload.bundle" "$ROOT/config/oink/dylib_stamps.txt"
head -5 "$L/ld.err"
cmp -l "$L/payload.bundle" "$ROOT/build/oink/payload.bundle" | wc -l
ls -l "$L/payload.bundle" "$ROOT/build/oink/payload.bundle"
