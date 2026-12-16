#!/bin/bash
# Link a module from this repo's objects with cctools-622.5.1 classic ld
# (built by toolchain/09-cctools-ld.sh). Objects go in the original's order,
# from config/<cfg>/linkorder.txt (tools/linkorder.py).
# Usage: tools/link.sh game|engine
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
# WSL path of the repo: /f/x (Git Bash) or /mnt/f/x (WSL) -> /mnt/f/x
W="$(echo "$ROOT" | sed -E 's#^(/mnt)?/([a-zA-Z])/#/mnt/\L\2/#')"
case "$1" in
  game)   mod=game;   cfg=game; out=game.so ;;
  engine) mod=engine; cfg=PREY; out=PREY ;;
  *) echo "usage: $0 game|engine"; exit 2 ;;
esac
B="$ROOT/build/$mod"
orig="$ROOT/orig/game_i386.so"; [ $mod = engine ] && orig="$ROOT/orig/PREY_i386"
L="$B/link"
rm -rf "$L"; mkdir -p "$L/obj"
: > "$L/filelist.txt"
while read -r rel; do
  [ -n "$rel" ] || continue
  o="$L/obj/${rel//\//__}"
  # the assembly the object came from: .fixed.s when it is current (check.py
  # leaves an old one behind when the fix-up changes nothing)
  sp="$B/${rel%.o}.s"; fx="$B/${rel%.o}.fixed.s"
  [ -f "$fx" ] && [ ! "$fx" -ot "$sp" ] && sp="$fx"
  src="$B/$rel"
  # objects GCC still emits in a different function order: reassemble with
  # the functions in the original's order (tools/asmorder.py)
  if grep -qxF "$rel" "$ROOT/config/$cfg/asmorder.txt" 2>/dev/null; then
    ${PYTHON:-python} -I "$ROOT/tools/asmorder.py" "$sp" "$orig" "$o.s"
    clang --target=i386-apple-darwin8 -c "$o.s" -o "$o.in.o"
    src="$o.in.o"; sp="$o.s"
  fi
  ${PYTHON:-python} -I "$ROOT/tools/oldobj.py" "$src" "$o" "$sp"
  echo "$W/build/$mod/link/obj/${rel//\//__}" >> "$L/filelist.txt"
done < "$ROOT/config/$cfg/linkorder.txt"
# The engine loads through dyld: classic ld copies the dylinker's id into the
# output, as Apple's crt1.o carries it from /usr/lib/dyld (Csu Makefile).
${PYTHON:-python} -I "$ROOT/tools/mkdylinker.py" "$L/dyld"
cat > "$L/link.sh" <<EOS
#!/bin/bash
SDK=/opt/sdk/MacOSX10.4u.sdk
cp "$W/toolchain/bin/ld-classic" /tmp/ld-classic && chmod +x /tmp/ld-classic
cd "$W/build/$mod/link"
EOS
if [ $mod = game ]; then
  cat >> "$L/link.sh" <<'EOS'
/tmp/ld-classic -arch i386 -bundle -macosx_version_min 10.4 -syslibroot $SDK \
  -L$SDK/usr/lib/gcc/i686-apple-darwin8/4.0.1 -filelist filelist.txt \
  -lstdc++ -lgcc_s.1 -lgcc -lSystem -o game.so 2> ld.err
EOS
fi
if [ $mod = engine ]; then
  cat >> "$L/link.sh" <<'EOS'
/tmp/ld-classic -arch i386 -dynamic -macosx_version_min 10.4 -syslibroot $SDK \
  -L$SDK/usr/lib/gcc/i686-apple-darwin8/4.0.1 dyld -filelist filelist.txt \
  -framework Cocoa -framework Carbon -framework IOKit -framework OpenGL \
  -framework CoreAudio -weak_framework OpenAL -weak_framework QuickTime \
  -lstdc++ -lgcc_s.1 -lgcc -lSystem -o PREY 2> ld.err
EOS
fi
echo 'echo "ld exit $?"; head -40 ld.err' >> "$L/link.sh"
MSYS_NO_PATHCONV=1 wsl -d prey-decomp -u root -- bash "$W/build/$mod/link/link.sh"
# ld copies the SDK stubs' time stamps; the originals have the build machine's
[ -f "$L/$out" ] && ${PYTHON:-python} -I "$ROOT/tools/dylibstamp.py" "$L/$out" "$ROOT/config/$cfg/dylib_stamps.txt"
# the original engine carries a post-link segment, __OINK (tools/addoink.py)
[ $mod = engine ] && [ -f "$L/$out" ] && ${PYTHON:-python} -I "$ROOT/tools/addoink.py" "$L/$out" "$orig"
true
