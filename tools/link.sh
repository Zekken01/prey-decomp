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
# names the scoreboard lists as DIFF, matched as whole words in the assembly
awk '$3=="DIFF"{print $4":"}' "$ROOT/config/$cfg/status.txt" 2>/dev/null > "$L/diff.txt" || true
# build the objects; with FB=1 only those with functions that do not match
# yet, which get the original's instructions (tools/asmfallback.py)
objects() {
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
  echo "$W/build/$mod/link/obj/${rel//\//__}" >> "$L/filelist.txt"
  if [ "$FB" = 1 ]; then
    grep -qF -f "$L/diff.txt" "$sp" || continue
    # the C version is still what the scoreboard scores
    ${PYTHON:-python} -I "$ROOT/tools/asmfallback.py" --names "$L/pass1" "$sp" "$orig" "$o.fb.s" "@$L/diff.txt" | grep -v ": 0 function" || true
    clang --target=i386-apple-darwin8 -c "$o.fb.s" -o "$o.fb.o" 2>&1 | grep -A2 "error:" | head -6
    src="$o.fb.o"; sp="$o.fb.s"
  fi
  ${PYTHON:-python} -I "$ROOT/tools/oldobj.py" "$src" "$o" "$sp" "$orig"
done < "$ROOT/config/$cfg/linkorder.txt"
}
FB=0 objects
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
  # Apple's crt1.o is one object, made with ld -r from start.o, crt.o and
  # dyld_glue.o (Csu Makefile); its symbol table order shows in the output
  cat >> "$L/link.sh" <<'EOS'
c=$(grep -n 'runtime__csu__start.o$' filelist.txt | cut -d: -f1)
mapfile -t csu < <(sed -n "${c},$((c+2))p" filelist.txt)
/tmp/ld-classic -r -keep_private_externs -arch i386 -o obj/crt1.o "${csu[@]}" 2> ld-r.err
sed -i "${c},$((c+2))d" filelist.txt
sed -i "$((c-1))a $PWD/obj/crt1.o" filelist.txt
[ "$c" = 1 ] && sed -i "1i $PWD/obj/crt1.o" filelist.txt && sed -i '2{/crt1.o$/d}' filelist.txt
EOS
  cat >> "$L/link.sh" <<'EOS'
/tmp/ld-classic -arch i386 -dynamic -macosx_version_min 10.4 -syslibroot $SDK \
  -L$SDK/usr/lib/gcc/i686-apple-darwin8/4.0.1 dyld -filelist filelist.txt \
  -framework Cocoa -framework Carbon -framework IOKit -framework OpenGL \
  -framework CoreAudio -weak_framework OpenAL -weak_framework QuickTime \
  -lstdc++ -lgcc_s.1 -lgcc -lSystem -o PREY 2> ld.err
EOS
  # the original exports only the symbols in this list (game.so imports
  # from it); ld keeps stubs only for exported coalesced functions
  ${PYTHON:-python} -I "$ROOT/tools/exportfilter.py" "$ROOT/config/PREY/exports.txt" "$L/filelist.txt" "$L/exports.txt"
  sed -i 's#-o PREY 2> ld.err#-exported_symbols_list exports.txt -o PREY 2> ld.err#' "$L/link.sh"
fi
echo 'echo "ld exit $?"; head -40 ld.err' >> "$L/link.sh"
MSYS_NO_PATHCONV=1 wsl -d prey-decomp -u root -- bash "$W/build/$mod/link/link.sh"
# second pass: the plain link names every data address; relink with the
# fallback for functions the scoreboard lists as DIFF
if [ -s "$L/diff.txt" ] && [ -f "$L/$out" ] && [ "${NOFALLBACK:-0}" != 1 ]; then
  mv "$L/$out" "$L/pass1"
  FB=1 objects
  MSYS_NO_PATHCONV=1 wsl -d prey-decomp -u root -- bash "$W/build/$mod/link/link.sh"
fi
# ld copies the SDK stubs' time stamps; the originals have the build machine's
[ -f "$L/$out" ] && ${PYTHON:-python} -I "$ROOT/tools/dylibstamp.py" "$L/$out" "$ROOT/config/$cfg/dylib_stamps.txt"
# the original engine carries a post-link segment, __OINK (tools/addoink.py)
# its contents come from build/oink/oink.rebuilt.bin when tools/oinkpack.py has
# rebuilt them from src/oink, else from the original
oinkseg=""; [ -f "$ROOT/build/oink/oink.rebuilt.bin" ] && oinkseg="$ROOT/build/oink/oink.rebuilt.bin"
[ $mod = engine ] && [ -f "$L/$out" ] && ${PYTHON:-python} -I "$ROOT/tools/addoink.py" "$L/$out" "$orig" ${oinkseg:+"$oinkseg"}
true
