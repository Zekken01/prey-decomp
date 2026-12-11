# Toolchain: Apple GCC 4.0.1 (build 5367), i686-apple-darwin8

Cross compiler used to reproduce the original Mac i386 code. Everything lives on F:; nothing is installed on C:.

## What exists

- WSL distro `prey-decomp` (Ubuntu 18.04), disk image `..\wsl\ext4.vhdx`.
- Apple GCC source: `/opt/src/gcc` (clone of `apple-oss-distributions/gcc`), tag `gcc-5367` checked out at `/opt/src/gcc-5367`.
- Compiler: `/opt/build/gcc-5367/gcc/cc1plus`. Reports `GNU C++ version 4.0.1 (Apple Computer, Inc. build 5367) (i686-apple-darwin8)`.
- Built as a 32-bit Linux program on purpose, so the compiler's internal integer width matches the original i386 Mac host.

## Rebuild from scratch

```
wsl --import prey-decomp "F:\fuck around\prey-decomp\wsl" "F:\fuck around\prey-decomp\wsl\bionic-rootfs.tar.gz" --version 2
wsl -d prey-decomp -u root -- bash "/mnt/f/fuck around/prey-decomp/toolchain/01-setup.sh"
wsl -d prey-decomp -u root -- bash "/mnt/f/fuck around/prey-decomp/toolchain/03-rebuild-and-test.sh" 5367 clean
```

Rootfs: `https://cloud-images.ubuntu.com/bionic/current/bionic-server-cloudimg-amd64-wsl.rootfs.tar.gz`
(SHA-256 `b04539d2412a711dd69738a736aa17626869b3cb23e21538961a96667c0b31a6`).

No source patches were needed. Host fixes are in the scripts:
- `/usr/include/asm` link, so `gcc-4.8 -m32` finds kernel headers.
- `-D_FILE_OFFSET_BITS=64`, so the 32-bit compiler can read files under `/mnt/f`.

## Compile one file

```
wsl -d prey-decomp -u root -- bash "/mnt/f/fuck around/prey-decomp/toolchain/cc.sh" in.cpp out.s -O2 -mdynamic-no-pic
```

Output is Darwin assembly text. `-b 5363` selects another build once it is built.

## Not done yet

- **Assembler.** There is no Darwin `as`, so output is `.s`, not `.o`. Needed for byte comparison: a cctools port, or an assembly-level comparer.
- **C and Objective-C** (`cc1`, `cc1obj`) fail to build: their bison grammar needs bison 2.3 or older ("YYLEX undeclared" with bison 3). C++ is unaffected.
- **Build 5363** (Xcode 2.4) is not built. Run `03-rebuild-and-test.sh 5363`.

## SDK (true Xcode 2.4.1 copy)

- Source: `sdk/xcode_2.4.1_8m1910_6936315.dmg` from archive.org item `apple-xcode-2.4.1-8m1910-for-macos` (SHA-1 `15204bc175c68c62045521c2b8df00760d1c4efc`, matches the item's metadata). Third-party copy of Apple-licensed software; never commit it.
- Two payloads are pulled from the image with 7-Zip into `sdk/xcode241/`:
  `Xcode Tools/Packages/MacOSX10.4.Universal.pkg/Contents/Archive.pax.gz` and `.../gcc4.0.pkg/Contents/Archive.pax.gz`.
- `sdk/unpack-xcode241.sh` unpacks them to `/opt/xcode241/` inside the distro and links `/opt/sdk/MacOSX10.4u.sdk` to the SDK.
- The shipped compiler in `gcc4.0.pkg` identifies as `4.0.1 (Apple Computer, Inc. build 5367)`: the same build as the cross compiler here.
- The compiler's own headers (`stdarg.h`, `xmmintrin.h`, `ppc_intrinsics.h`, and others) are taken from the SDK: `usr/lib/gcc/i686-apple-darwin8/4.0.1/include`.
- An earlier third-party SDK copy (`sdk/MacOSX10.4u.sdk.tar.xz`, phracker/MacOSX-SDKs) came from a later Xcode and is not used. It is kept at `/opt/sdk-phracker` for comparison only.

## Smoke test

`smoke/run.sh` compiles `smoke/smoke.cpp` with and without PIC. The output uses the same section names as the original binaries (`__textcoal_nt`, `__IMPORT,__jump_table`, `__IMPORT,__pointers`) and `___i686.get_pc_thunk` under PIC.

## Host qsort

GCC 4.0 sorts stack variables by size with `qsort` and no tie-break
(`cfgexpand.c`, `stack_var_size_cmp`). Equal-size locals therefore land in an
order set by the host C library. Prey was compiled on Mac OS X, whose `qsort`
is FreeBSD's (Libc-391, FreeBSD rev 1.12); glibc's is a merge sort and orders
ties differently.

`cc.sh` preloads `/opt/bsdqsort.so`, built from `tools/bsdqsort.c`:

    wsl -d prey-decomp -u root -- gcc -m32 -O2 -shared -fPIC -nostdlib -o /opt/bsdqsort.so "/mnt/f/fuck around/prey-decomp/tools/bsdqsort.c"

`cc1plus` is a 32-bit binary, so the library must be too. Set `NO_BSDQSORT=1`
to compile without it. Effect on a full rebuild: engine +189 matching
functions, game +297.
