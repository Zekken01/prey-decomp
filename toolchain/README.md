# Toolchain

Cross compiler, linker and assembler that reproduce the original Mac i386 code. They run in a dedicated WSL distro named `prey-decomp` (Ubuntu 18.04). [`docs/BUILDING.md`](../docs/BUILDING.md#setup) has the short setup; this file has the details.

Run every command from the repository root. The scripts find the repository from their own location.

## Compilers

| Build | Used for |
|---|---|
| **5363** (Xcode 2.4) | the engine, `game.so`, and their C and Objective-C files. `cc.sh` uses it by default. |
| **5341** (Xcode 2.3) | SecuROM (`src/oink/`) |

Both are Apple GCC 4.0.1 from [apple-oss-distributions/gcc](https://github.com/apple-oss-distributions/gcc), built as 32-bit Linux programs on purpose, so that the compiler's internal integer width matches the original i386 Mac host. Sources go to `/opt/src/gcc-<build>`, compilers to `/opt/build/gcc-<build>/gcc`.

## Build from scratch

```
wsl --import prey-decomp <repo>\wsl <ubuntu-18.04-wsl-rootfs.tar.gz> --version 2
wsl -d prey-decomp -u root -- bash toolchain/01-setup.sh
wsl -d prey-decomp -u root -- bash toolchain/03-rebuild-and-test.sh 5363 clean
```

Rootfs: `https://cloud-images.ubuntu.com/bionic/current/bionic-server-cloudimg-amd64-wsl.rootfs.tar.gz`
(SHA-256 `b04539d2412a711dd69738a736aa17626869b3cb23e21538961a96667c0b31a6`).

For SecuROM as well:

```
wsl -d prey-decomp -u root -- bash toolchain/03-rebuild-and-test.sh 5341 clean
wsl -d prey-decomp -u root -- bash toolchain/10-cc1-5341.sh
```

Then unpack the SDK and build the `qsort` shim (both below). The smoke test at the end of `03-rebuild-and-test.sh` works without either.

What the scripts adapt for a modern host:

- `/usr/include/asm` is linked, so `gcc-4.8 -m32` finds the kernel headers.
- `-D_FILE_OFFSET_BITS=64` lets the 32-bit compiler read files under `/mnt`.
- One line is added to `c-parse.in`: Bison 3 no longer defines `YYLEX`. The parser behaves the same.

## Compile one file

```
wsl -d prey-decomp -u root -- bash toolchain/cc.sh in.cpp out.s -O2 -mdynamic-no-pic
```

The output is Darwin assembly text. The compiler proper (`cc1`, `cc1plus`, `cc1obj`, `cc1objplus`) follows from the file extension. `-b <build>` picks another build. For work on this project use `tools/one.sh`, which adds each module's flags and assembles the result.

## Linker and assembler

Download [cctools-622.5.1](https://github.com/apple-oss-distributions/cctools/tree/cctools-622.5.1) to `upstream/cctools-dl/src/cctools-cctools-622.5.1`, then:

```
wsl -d prey-decomp -u root -- bash toolchain/09-cctools-ld.sh
wsl -d prey-decomp -u root -- bash toolchain/11-cctools-as.sh
```

- `09-cctools-ld.sh` builds Apple's classic `ld` as `toolchain/bin/ld-classic`. `ldcompat/` supplies the Mach headers and calls that Linux lacks. It needs the SDK.
- `11-cctools-as.sh` builds Apple's `as` as `toolchain/bin/as-classic`, for the SecuROM objects only, because it reads `.stabs` directives. Run it after the linker.

The engine and `game.so` are assembled with LLVM on Windows (`clang --target=i386-apple-darwin8`).

## SDK

- The SDK is the Mac OS X 10.4u SDK from Xcode 2.4.1 (build 8M1910), image `xcode_2.4.1_8m1910_6936315.dmg`, SHA-1 `15204bc175c68c62045521c2b8df00760d1c4efc`. It is Apple-licensed software; never commit it.
- Two payloads are taken from the image with 7-Zip:

| From `Xcode Tools/Packages/` | To |
|---|---|
| `MacOSX10.4.Universal.pkg/Contents/Archive.pax.gz` | `toolchain/sdk/xcode241/MacOSX10.4.Universal/Archive.pax.gz` |
| `gcc4.0.pkg/Contents/Archive.pax.gz` | `toolchain/sdk/xcode241/gcc4.0/Archive.pax.gz` |

- `sdk/unpack-xcode241.sh` unpacks them to `/opt/xcode241` inside the distro and links `/opt/sdk/MacOSX10.4u.sdk` to the SDK.
- The compiler's own headers (`stdarg.h`, `xmmintrin.h` and others) come from the SDK: `usr/lib/gcc/i686-apple-darwin8/4.0.1/include`.
- SDKs repackaged from a later Xcode have different headers. Use this one.

## Host qsort

GCC 4.0 sorts stack variables by size with `qsort` and no tie-break (`cfgexpand.c`, `stack_var_size_cmp`). Locals of equal size therefore land in an order set by the host's C library. Prey was compiled on Mac OS X, whose `qsort` is FreeBSD's (Libc-391, FreeBSD rev 1.12); glibc's is a merge sort and orders ties differently.

`cc.sh` preloads `/opt/bsdqsort.so`, built from `tools/bsdqsort.c`:

```
wsl -d prey-decomp -u root -- gcc -m32 -O2 -shared -fPIC -nostdlib -o /opt/bsdqsort.so tools/bsdqsort.c
```

The compiler is a 32-bit program, so the library must be too. Set `NO_BSDQSORT=1` to compile without it.

## Diagnostic compilers

These print what the compiler decides. They helped to find source forms and are not needed for a build. None of them changes the matching compiler.

| Script | What it adds |
|---|---|
| `04-build-dbg.sh` | `gcc-5363-dbg`: call-graph dumps with the inliner's priorities |
| `05-build-dbg-peep.sh` | peephole2 scratch-register picks, in the debug compiler |
| `06-trace-build.sh` | `gcc-5363t`: peephole2 picks on stderr (`PEEP2_TRACE`). The next four extend it. |
| `07-cg-trace-build.sh`, `08-cg-order-trace.sh` | call-graph analysis order (`CG_TRACE`), function emission order (`CG_ORDER`) |
| `10-expr-trace.sh` | how store addresses are folded (`EXPR_TRACE`) |
| `12-slot-trace.sh` | stack slot packing (`SV_TRACE`), for `tools/slotsolve.py` |
| `13-build-l2r.sh`, `14-build-nocheck.sh` | experiments: left-to-right argument evaluation, and Apple's configure options |
| `15-apple-cc.sh` | runs Apple's own build 5367 binaries from Xcode 2.4.1 on Linux, through `applecc/machorun.c` (`CCBUILD=apple`) |

`04-build-versions.sh` builds several Apple builds in a row for comparison, for example `04-build-versions.sh 5367 5370`.
