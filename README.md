# Prey 1.4 for Windows, decompilation

**In progress.** The goal is C++ source that compiles to the same code as the last Windows release of **Prey** (Human Head Studios, 2006), version 1.4 of 20 November 2007. It starts from the finished decompilation of the Mac version 1.2, which is on the branch [`mac-1.2`](https://github.com/Zekken01/prey-decomp/tree/mac-1.2).

| Original | What | State |
|---|---|---|
| `gamex86.dll`, 20 September 2007 | game library | **100%: rebuilds byte-identical**, SHA-256 `74d436d376ba1447…` |
| `PREYDed.exe` | dedicated server | **83.0% of the code bytes match**, addresses included |
| `prey.exe` | client | **80.6% of the code bytes match**, addresses included |

The game library is compiled and linked from the source here with Microsoft's own tools, and the result is the original file, byte for byte. Its link time and debug identifier are set to the original's values afterwards. To build and compare it:

```
python tools/win/cc.py src/game src/game/2005idlib.vcproj build/win/idlib sp1
python tools/win/cc.py src/game src/game/2005game.vcproj build/win/game sp1
python tools/win/link.py build/win/game build/win/idlib build/win/link/gamex86.dll orig/gamex86_2007-09-20.dll
```

For the two engines the figure leaves out the padding between functions and includes Microsoft's runtime. A function matches if its bytes are the same and everything it refers to is where the rest of the program expects it (`tools/win/check.py`). They are not linked yet.

One function in `idLib/Lexer.cpp`, `DoubleByteShare`, is a stand-in. The original had some function there that nothing called; the linker dropped it, and only its effect on the order of other functions is left. No code of it is in the original file, so its real name and contents are not known.

[`config/win/PLAN.md`](config/win/PLAN.md) has the details and the order of work.

The 1.4 game installation also contains an older `gamex86.dll` of September 2006, which the newer one replaces. It is not a target.

What is known so far:

- All three were built with Visual C++ 2005 Service Pack 1 (14.00.50727.762), without link-time code generation.
- The compiler settings are those in the Prey SDK's own project files.
- The game library is the source of the Prey SDK with few changes: double-byte text in `idLexer`, which only the game library has and the engine does not, a flag set while menus and the HUD are drawn, and vomiters that no longer spawn movables.
- The client contains the level editor and the other Doom 3 tools, which the Mac version lacks. Doom 3's GPL source provides them.
- About 90% of the server's functions are the same as in the client, addresses aside (`tools/win/overlap.py`).
- The Windows files have no function names. Names come from the Mac binaries, and from the Linux 1.4 game library, which exports about 14,500 of them.
- Steam's `prey.exe` is encrypted. The 1.4 patch for the CD version contains the same file without encryption; `config/win/originals.txt` lists the expected files.

The originals are not in this repository. You need your own copy of the game.

Everything below describes the Mac version. Its build does not work on this branch, because `src/game/game`, `src/game/Prey`, `src/game/idLib` and six shared headers are the Windows ones here; use the branch `mac-1.2` for it.

---

# Prey (2006) Decompilation

A byte-matching decompilation of **Prey** (Human Head Studios, 2006). The target is the Mac OS X Intel build of version 1.2, compiled by Aspyr on 2006-12-07.

The C++ source here compiles, with the same compiler Aspyr used, to the same machine code as the original binaries, function by function:

| Binary | Role | Functions byte-identical | Code bytes |
|---|---|---|---|
| `game.so` | game library | **12,169 / 12,169 (100%)** | 100% |
| `PREY` | engine | **7,688 / 7,688 (100%)** | 100% |
| SecuROM in `__OINK`: bundle | copy protection | **150 / 150 (100%)** | 100%, links byte-identical |
| SecuROM in `__OINK`: loader | copy protection | **29 / 29 (100%)** | 100%; the whole `__OINK` rebuilds byte-identical |

Every function in all three programs has source here and compiles to the original's machine code. See [How matching works](#how-matching-works) and [Known limitations](#known-limitations).

Both linked binaries rebuild byte-identical to the originals, the engine's SecuROM segment included:

| Output | SHA-256 |
|---|---|
| `build/game/link/game.so` | `44aa7701ec304ff8…` (same as `game_i386.so`) |
| `build/engine/link/PREY` | `463d2d9d56374780fb1661dfb361ddf23a4a95b6b90e28fd7bf4c653a17f9306` (same as `PREY_i386`) |

For the engine this needs link-time aids, listed under [Linking from source](#linking-from-source): the order of some functions and data, some local symbol numbers and the export list are taken from the original. Every instruction comes from this repository's source.

The repository contains source code only. It contains no game data, no original binaries and no Apple software. To build and verify it you need your own copy of Prey for Mac.

---

## Contents

- [Requirements](#requirements)
- [Setup](#setup)
- [Building and verifying](#building-and-verifying)
- [Repository layout](#repository-layout)
- [Sources](#sources)
- [How matching works](#how-matching-works)
- [Contributing](#contributing)
- [Known limitations](#known-limitations)
- [Credits](#credits)

## Requirements

- **Windows 10 or 11 with WSL 2.** The compiler runs in a dedicated WSL distro. The comparison tools run on Windows.
- **Prey 1.2 for Mac OS X.** You need the universal `PREY` executable and `game.so` (Aspyr release).
- **Xcode 2.4.1** (build 8M1910) disk image, from Apple. Only its Mac OS X 10.4u SDK and GCC 4.0 header packages are extracted.
- **On Windows:**
  - Python 3.
  - Git for Windows (for Git Bash).
  - LLVM: `clang`, `llvm-objdump`, `llvm-nm` and `llvm-cxxfilt` on `PATH`.
  - 7-Zip.

## Setup

All scripts work from any checkout on a drive WSL can see; they find the repository from their own location.

### 1. Original binaries

Extract the i386 slices into `orig/`:

```
python tools/thin.py <Prey.app>/Contents/MacOS/PREY orig/PREY_i386
python tools/thin.py <path to>/game.so              orig/game_i386.so
```

### 2. Compiler

The compiler is **Apple GCC 4.0.1, build 5363** (Xcode 2.4). It is built from [Apple's published source](https://github.com/apple-oss-distributions/gcc) as a 32-bit Linux cross compiler targeting `i686-apple-darwin8`. The build scripts add one line to its C grammar so that Bison 3 accepts it; code generation is unchanged.

```
wsl --import prey-decomp <repo>\wsl <ubuntu-18.04-wsl-rootfs.tar.gz> --version 2
wsl -d prey-decomp -u root -- bash toolchain/01-setup.sh
wsl -d prey-decomp -u root -- bash toolchain/03-rebuild-and-test.sh 5363 clean
```

Details, rootfs hash and debug builds are in [`toolchain/README.md`](toolchain/README.md).

Build 5363 is the one that matches the game and engine. Build 5341 does not match `ShortSwap`, and builds 5367 and 5370 match about 4% fewer functions; none of 5341, 5367 or 5370 did better than 5363 on the files that were hardest to match. SecuROM was built with 5341 (see [SecuROM](#securom-__oink)).

### 3. Mac OS X 10.4u SDK

1. Open the Xcode 2.4.1 image with 7-Zip and go to `Xcode Tools/Packages/`.
2. Extract `Contents/Archive.pax.gz` of two packages:
   - `MacOSX10.4.Universal.pkg` to `toolchain/sdk/xcode241/MacOSX10.4.Universal/Archive.pax.gz`
   - `gcc4.0.pkg` to `toolchain/sdk/xcode241/gcc4.0/Archive.pax.gz`
3. Unpack them inside the distro:

```
wsl -d prey-decomp -u root -- bash toolchain/sdk/unpack-xcode241.sh
```

The SDK ends up at `/opt/sdk/MacOSX10.4u.sdk`.

### 4. BSD qsort shim

GCC sorts stack variables with the host's `qsort`, and its ties depend on the C library. Prey was compiled on Mac OS X, which uses FreeBSD's `qsort`. Build the shim that `toolchain/cc.sh` preloads:

```
wsl -d prey-decomp -u root -- gcc -m32 -O2 -shared -fPIC -nostdlib -o /opt/bsdqsort.so tools/bsdqsort.c
```

Without it, about 500 fewer functions match.

## Building and verifying

Build and score a whole module from PowerShell:

```
pwsh tools/build.ps1 game -Check
pwsh tools/build.ps1 engine -Check
```

`-Check` assembles every object with LLVM and compares each function with the original. Relocated bytes are masked. It prints the totals, and `progress.py --write` saves them to `config/<binary>/status.txt`.

Work on one file from Git Bash:

```
tools/one.sh engine renderer/tr_deform.cpp
python tools/compare.py build/engine/renderer/tr_deform.o orig/PREY_i386
python tools/ndiff.py   build/engine/renderer/tr_deform.o orig/PREY_i386 <mangled symbol> 4
```

`compare.py` also checks the string and float literals each function refers to. Set `CHECK_DATA=0` to skip that.

### Relink check

`compare.py` masks every byte a relocation patches, so on its own a MATCH does not show that calls, globals and stubs point at the right place. `tools/relink.py` checks that. It acts as a placement linker:

1. It takes every function `compare.py` calls MATCH.
2. It resolves each relocation against the original binary's addresses: functions, data symbols, strings, float literals, stubs and non-lazy pointers, switch tables and Objective-C records.
3. It writes each function at its original address in a copy of the original binary.

A relinked function equal to the original proves its relocations reach the same targets.

```
python tools/relink.py build/game   orig/game_i386.so build/relink/game_i386.so
python tools/relink.py build/engine orig/PREY_i386    build/relink/PREY_i386
```

The full link from source ([Linking from source](#linking-from-source)) now supersedes this check: both rebuilt files are byte-identical to the originals, so every matching function sits at its original address with every reference resolved.

Some references are settled by content rather than by address: about 2,400 in `game.so` and 2,100 in `PREY`. These point to strings, constants or CFString records that the original keeps in several identical copies. The original's copy is accepted when it holds the same bytes.

The first run found four engine functions that matched under `compare.py` but pointed somewhere else. All four are fixed:

- `MAX_CONSOLE_LINES` is 128, not 32.
- `listBeams` is registered without argument completion.
- `SoundFX_Comb::Initialize` allocates with `Mem_Alloc`.
- `FreeOpenALSource` uses the EAX 5.0 source GUID.

### Linking from source

`tools/link.sh` links a whole module from this repository's objects alone, with Apple's classic `ld` from cctools-622.5.1, the linker Xcode 2.4.1 used for i386. Download [Apple's source](https://github.com/apple-oss-distributions/cctools/tree/cctools-622.5.1) to `upstream/cctools-dl/src/cctools-cctools-622.5.1`, then build the linker once:

```
wsl -d prey-decomp -u root -- bash toolchain/09-cctools-ld.sh
```

The script builds `ld` as a 32-bit Linux program. `toolchain/ldcompat` supplies the Mach headers and calls that Linux lacks: `vm_allocate` on `mmap`, a `host_info` that always fails (so `-arch` is required), and no ProjectBuilder or bootstrap server. Apple's thread-state and byte-order headers are copied from the 10.4u SDK at build time.

Then link, after a full build:

```
python tools/linkorder.py build/game   orig/game_i386.so config/game/build_list.txt config/game/linkorder.txt
python tools/linkorder.py build/engine orig/PREY_i386    config/PREY/build_list.txt config/PREY/linkorder.txt
bash tools/link.sh game
bash tools/link.sh engine
```

- `linkorder.py` puts the objects in the original's link order, read from where each object's code sits in the original.
- `oldobj.py` removes `LC_VERSION_MIN_MACOSX` from each LLVM-assembled object, because 2006 `ld` rejects it.
- `mkdylinker.py` writes a stand-in for `/usr/lib/dyld`, which the SDK does not ship. Apple's Csu Makefile puts dyld on the `crt1.o` link line, which is how an executable gets `LC_LOAD_DYLINKER`.
- The runtime start files are this repository's own `runtime/` objects, not the SDK's `crt1.o` and `bundle1.o`.

Neither module is linked with `-dead_strip`: the originals keep every global function.

Both outputs are byte-identical to the originals. Their source objects are compiled from this repository; these link-time aids fill the gaps the source does not close:

- **Order** (`tools/asmorder.py`, objects listed in `config/*/asmorder.txt`): puts functions, unwind records, exception tables, jump tables, constants, strings, literals and data in the original's order where GCC's emission order differs. Only the order changes; every function is still the compiled one.
- **Assembly fallback** (`tools/asmfallback.py`, engine only): no longer used, because no function is listed as `DIFF` in `config/PREY/status.txt`. If a change makes a function differ and it is listed there again, the link takes that function's instructions from your own `orig/PREY_i386`, so the rest of the file can still be compared.
- **Local symbols** (`tools/oldobj.py`): each object's local symbols follow the original's order. A numbered local (`name.1234`) gets the original's number when ours differs: GCC numbers them by counting every declaration before them, headers included.
- **`__OINK`** (`tools/addoink.py`, engine only): the original engine ends with a 94,376-byte `__OINK` segment added after linking. It is SecuROM for Mac: a small loader, which hooks the first static initializer, and a triple-DES encrypted Mach-O bundle. The link takes it as `tools/oinkpack.py` rebuilds it from `src/oink/` (or, if that has not been run, copies it from your own `orig/PREY_i386`), with that initializer entry; see [SecuROM (`__OINK`)](#securom-__oink).
- **Exports** (`tools/exportfilter.py`, `config/PREY/exports.txt`): the engine is linked with the original's export list, so the same symbols are private externs.
- **`crt1.o`**: built with `ld -r` from this repository's `runtime/csu` objects, as Apple shipped it.

Neither output has been run: that needs an Intel Mac with Mac OS X 10.4 to macOS 10.14, and the game data.

### SecuROM (`__OINK`)

`__OINK` holds two programs, both decompiled on their own in `src/oink/`: a small loader, which runs first and decrypts the second, and the SecuROM bundle itself. Both were built at `-O0` (`tools/flags_oink.txt`) with Apple GCC build 5341 (Xcode 2.3), not the 5363 that built the game: 5363 loads 16-bit values at `-O0` with `movzwl` where 5341, like the original, uses `movl`. `toolchain/10-cc1-5341.sh` builds that compiler. The objects are assembled with Apple's classic `as` (cctools-622.5.1, ported by `toolchain/11-cctools-as.sh`), which keeps the stabs of the files SecuROM built with `-g`. The bundle keeps its symbol table; the loader has none, so `tools/oinkloader.py` wraps it in a Mach-O file with the names in `config/oink/loader.txt`, most of them ours.

```
python tools/oinkextract.py                  # writes build/oink/payload.bundle from orig/PREY_i386
tools/oinkcc.sh securom/secunda.c            # compile one file and compare it with the bundle
python tools/oinkloader.py                   # writes build/oink/loader.macho, the loader with names
OINK_TARGET=build/oink/loader.macho tools/oinkcc.sh loader/des.c   # compare against the loader
```

The loader:

| File | What it does | Functions matching |
|---|---|---|
| `csu/start.s`, `crt.c`, `dyld.s` | Apple's Csu-58 start code (`crt.c` built `-O -DCRT1`), not the engine's newer Csu | 1 / 1, 2 / 2, 2 / 2 |
| `loader/loader.c` | finds dyld and Carbon functions, decrypts the bundle, links it from memory, calls its `do_main`, then puts back and runs the engine initializer it took over; debug messages are stored scrambled and never printed | 6 / 6 |
| `loader/des.c` | Phil Karn's public-domain DES, adapted for triple DES in CBC mode | 18 / 18 |

The bundle:

| File | What it does | Functions matching |
|---|---|---|
| `crt/darwin-crt3.c` | GCC's bundle start-up code | 11 / 11 |
| `securom/secheck.c` | entry point, messages, keys | 6 / 6 |
| `securom/checkdisc.c` | the disc check | 3 / 3 |
| `securom/readframework.c`, `readX.c` | raw sector reads through IOKit | 15 / 15, 21 / 21 |
| `mixer/pstring/pstring.c`, `mixer/enc2str/enc2strNew.cpp` | Pascal strings, scrambled-string decoding; built `-g` in SecuROM's own tree, rebuilt line for line from their stabs | 2 / 2, 3 / 3 |
| `securom/lspmodif.c`, `lspcalc.c` | the expected disc layout from the key | 7 / 7, 2 / 2 |
| `securom/checksum.c` | sector 16 and hash checks | 5 / 5 |
| `securom/secunda.c` | timed reads across the disc's gaps ("Secunda") | 22 / 22 |
| `securom/analyze.c`, `priority.c` | scoring the timings, thread-priority hooks | 15 / 15, 3 / 3 |
| `securom/hwid.c`, `clock.c` | hardware ID, timer | 11 / 11, 6 / 6 |
| `securom/prefs.c`, `prefsX.c` | stored results (CFPreferences) | 9 / 9, 7 / 7 |
| `securom/md5.c` | RSA's 1990 MD5 | 5 / 5 |

`tools/oinklink.sh` links the bundle from source with classic `ld` (objects in `config/oink/linkorder.txt` order, Apple's Csu-58 `bundle1.s` first, exports limited to `config/oink/exports.txt`) and sets the dylib time stamps and versions of SecuROM's build machine (`config/oink/dylib_stamps.txt`). The result is byte-identical to the decrypted original, symbol table and stabs included. What it took, besides the source:

- `CalcLspModif` and the thread-priority hooks were object files of their own (the file names `lspcalc.c` and `priority.c` are ours): the symbol table groups each object's symbols, and theirs stand apart.
- `rd.33692` is given as an asm label: GCC numbers a function's static by its declaration count, which depends on headers we do not have.
- The bundle's last 7 bytes are encrypted as a full DES block, like the rest (`des3_cbc` runs whole blocks); `tools/oinkextract.py` once kept them as cleartext, which made `set_my_thread_priority` look damaged.
- The large global arrays carry `SR_NATURAL_ALIGN`: Apple's GCC aligns arrays of 32 bytes or more to 32 bytes, and the original's globals have no such padding.

`tools/oinkloaderlink.sh` links the loader the same way (Csu-58's `crt1.o` made with `ld -r -keep_private_externs`, then `loader.c` and `des.c`) at the default base; `start` lands at 0x2314, where the original's leftover thread state puts it. Its pointer variables are named `my_BlockMove` and so on: the names are not in the binary, but GCC writes the non-lazy pointer table in hash order of the names, and only that naming gives the original's order.

`tools/oinkpack.py` then does what SecuROM's protection tool did and rebuilds the whole 94,376-byte `__OINK`, byte-identical to the original's:

- the loader image goes 0x28ca000 higher, at 0x28cb000; the tool cleared its Mach-O header but for the end of the `LC_UNIXTHREAD` state, and moved the non-lazy pointers up by the same amount;
- `crt1.o`'s jump through `dyld_func_lookup_pointer` goes through the engine's own `(__DATA,__dyld)` slot instead;
- the bundle goes at 0x28d1000, followed by its last string-table byte and the 48-byte block `do_main()` is passed (`config/oink/checkparams.txt`, SecuROM's data for Prey); the bundle and that block's first 32 bytes are triple-DES encrypted in CBC mode with a zero IV, with the keys the loader reads from the block's last 16 bytes.

`tools/link.sh engine` uses the rebuilt segment when `build/oink/oink.rebuilt.bin` exists, so the engine's byte-identical link takes `__OINK` from source too.

The run order: `python -I tools/oinkextract.py` (for comparing), `tools/oinklink.sh`, `tools/oinkloaderlink.sh`, `python -I tools/oinkpack.py`.

### Compiler settings

| Module | Flags | Defines |
|---|---|---|
| `game.so` | `tools/flags.txt` (`-fPIC`) | `MACOS_X __DOOM__ GAME_DLL HUMANHEAD NDEBUG` |
| `PREY` | `tools/flags_engine.txt` (`-mdynamic-no-pic`) | `MACOS_X __DOOM_DLL__ ID_ENABLE_CURL=1 HUMANHEAD NDEBUG` |

Both modules share these flags: `-O3 -fomit-frame-pointer -march=prescott -mno-sse3 -mfpmath=sse -finline -finline-limit=1000 -fno-common -fpermissive -fvisibility-inlines-hidden`.

Third-party code and the C runtime use their own flag files, listed in `config/PREY/flags_dirs.txt`. Only libcurl and vorbis contain SSE3 instructions; the C++ code has none. Vorbis is built with `-mno-sse3` all the same: this GCC still emits `fisttp` for it, and the binary's numbered statics count no SSE3 builtin declarations.

## Repository layout

```
src/game/            all source for both binaries, laid out like Prey's own tree
  game/ Prey/        game code (Prey SDK)
  idLib/             shared library (Prey SDK)
  cm/                collision models (Prey SDK, first release)
  framework/ renderer/ sound/ ui/ sys/ tools/   engine (Doom 3 GPL + Human Head changes)
  punkbuster/        PunkBuster client/server glue (from disassembly)
  curl/ runtime/     libcurl, C runtime start files
src/oink/            SecuROM for Mac, the payload of the engine's __OINK segment
config/PREY/         engine: symbols, build list, per-directory flags, scoreboard
config/game/         game.so: the same
config/oink/         SecuROM: link order, exports, dylib stamps, the checkParams block
tools/               build, compare and analysis scripts
toolchain/           compiler build scripts and notes
orig/                original binaries (not committed)
upstream/            pristine source trees (not committed)
build/               objects, links and scratch output (not committed)
```

Comment markers in the source:

- `MACPORT`: an edit that makes the Windows-only SDK build with GCC on the Mac. The comment gives the reason.
- `HUMANHEAD`: Prey's engine code with no upstream source, written from the disassembly.
- `DECOMP`: a source form chosen only because it reproduces the original code. Examples are declaration order, or dead code that changes which SSA names the compiler reuses.
- `UNVERIFIED`: a reconstructed name the binary does not confirm.

## Sources

Code starts from published source wherever it exists. Everything else is written from the disassembly.

| Source | Used for |
|---|---|
| Prey SDK, 2006-10-13 release ([duke4ever Prey files](https://duke4ever.altervista.org/prey/files.html)) | Game code, `idLib`, and Prey's engine interface headers. Its `licensee.h` says `Prey 1.2`, matching the binaries. |
| Prey SDK, 2006-10-09 release (same page) | `cm/` only. This release shipped Human Head's collision-model source by mistake, and the next release removed it. |
| [Doom 3 GPL source](https://github.com/id-Software/DOOM-3) | The rest of the engine. Prey forked from an earlier Doom 3, so files were changed back wherever the binary shows Prey's code. `config/PREY/doom3_copied.txt` lists them. |
| [libcurl](https://curl.se/), [libogg/libvorbis](https://xiph.org/vorbis/), [libjpeg](https://ijg.org/), Apple [Csu](https://github.com/apple-oss-distributions/Csu) | Statically linked third-party code, at the versions the binary contains. |
| Disassembly only | Human Head's engine additions, the Mac system layer, and PunkBuster. For PunkBuster, the signatures of a few functions, such as `PbAuthClient` and the client's `AddEvent`, were checked against the PunkBuster SDK. |

Human Head's engine additions include GUI window classes, game portals, mesh deforms, render demos and sound areas.

### What the binaries revealed

- **Engine age:** Prey's engine predates Doom 3 1.3.
  - No expansion key.
  - No `renderEntity_t::xrayIndex`.
  - `unsigned int` file timestamps.
  - `draw_exp_stub.cpp` on the Mac.
- **Removed code:**
  - No Logitech LCD support on the Mac.
  - Only `idSIMD_Generic` in the i386 build.
- **Recovered from the binary:**
  - Class layouts: `idSessionLocal`, `idRenderSystemLocal`, `idRenderWorldLocal`, `idRenderEntityLocal`, `idMD5Mesh` and the sound classes.
  - Cvar tables, the material `infoParms` table, sound-shader keywords and the server rate table.
- **SDK edits:** some lines marked `//HH rww SDK` were changed for the public SDK. Restoring the shipped form fixed whole files.

## How matching works

The code was compiled with Apple GCC 4.0 at `-O3`, which decides some details from compiler state rather than from the source. These are the rules found so far, and the source changes that control them:

| Effect | Cause in GCC 4.0 | Source-level fix |
|---|---|---|
| Scratch register in `movl mem,%r; testl %r,%r` | peephole2 keeps a search position across functions in a file | Fix the file's emission order first |
| Function emission order | Call-graph postorder and inline-clone ownership, not definition order | Move definitions; change which inline helpers a function uses |
| Swapped `cmp` or address operands | `fold` puts the lower SSA version first, on every pass. Loop-header copying and ivopts reuse the names of statements removed earlier, last removed first | Work out from the tree dumps (`-fdump-tree-all`) how many more or fewer names have to be free, then find the source form that gives that number, such as passing `c_str()` instead of an `idStr` |
| Stack slot order | Locals sorted by size; ties keep declaration order through BSD `qsort` | Reorder declarations |
| A small conditional block placed inline or out of line | Branch prediction from the form of the test | `> 0` instead of `!= 0`; a `switch` with `case 0: break;` |
| Count-up vs count-down loops | ivopts takes candidates in SSA-version order | Free SSA names earlier |
| A test after a loop kept or removed | Jump threading uses the loop's exit condition | `i != MAX` or a `break` keeps a later `i >= MAX` test; `i < MAX` lets GCC remove it |
| Shared vs duplicated return blocks, extra register copies | crossjumping and register coalescing on the whole function | Nest the body in the test instead of returning early, or the reverse; join nested tests with `&&`; write two identical branches out separately (`idMaterial::ParseMaterial`) |

Emission order can be read off the compiler: build the debug compiler (`toolchain/04-build-dbg.sh`), dump the call graph with `-fdump-ipa-cgraph`, and replay it. A function is emitted at the newest node it contains, so inline copies (clones) made late move it late. Static destructors (`___tcf_N`) are created after every function is parsed and before inlining, so where the original puts them shows which functions contain no inline copies at all.

Swapped `test` and `xchg` register operands are not a compiler effect: Apple's assembler encodes them the other way round from LLVM's, and `tools/asfix.py` corrects for it.

The fixes that are not natural code are marked `DECOMP` in the source.

## Contributing

All functions match, so a change should keep them matching. If an edit makes a function differ, or you want to replace a `DECOMP` form with more natural code:

1. **Pick a function.** `tools/compare.py` lists the functions of an object that differ.
2. **Compare.** Compile its file with `tools/one.sh`, then diff the function with `ndiff.py` or `fdiff.py`.
3. **Check the structure first.** If calls or field reads differ, read the original with `picdis.py` and `calltrace.py`. In functions written from the disassembly, compare:
   - **Control flow:** run `tools/cfgwalk.py <function name>`. It walks both versions in parallel and reports branches and blocks that really differ, whatever the layout.
   - **Call sequences:** run `picdis.py` on the original and on our own link (`build/engine/link/PREY`, or `pass1` beside it when the fallback is in use), so stub calls resolve to names in both.
   - **Cleanup blocks:** the destructor calls before each `_Unwind_Resume` list the objects and temporaries alive at that point. Two `idStr::FreeData` calls straight after a call mean two temporaries rather than a local.
   - **Frame size and slot gaps:** an unexplained gap between two locals gives a buffer's real size (`idEditField::AutoComplete`), and a local that stays in memory in the original but not in ours points to a `memset` (`ParseMesh`).
   - **Field offsets and constants:** compare them as a set, ignoring registers. A field or constant that only one side uses is a logic error, not codegen.
   - **Allocation size arithmetic:** `_alloca16` adds 15 bytes before rounding and `_alloca` does not, so the constant in the size calculation shows which one the original used.
4. **Then check the codegen.** If only registers, slots or operand order differ, use the table above, and these tools:
   - `pvar.py` compiles many variants of one function at once in a scratch tree and scores each. The source file is not touched.
   - `formsolve.py` generates equivalent source forms itself and searches them; `control` adds control-flow forms.
   - `ordsolve.py` searches a file's definition order for the original's emission order. `ordmove.py` and `anneal.py` are older, slower versions.
   - `peepstate.py` shows which scratch-register state each function needs and which one it is entered with.
   - `slotsolve.py` reorders declarations to reach the original's stack slots. It needs a trace from `toolchain/12-slot-trace.sh`.
   - `autoswap.py` tries one-site rewrites unattended and keeps an edit only when the edited function itself matches. A higher match count for the file does not prove an edit is right.
5. **Relink.** Run `tools/link.sh` and compare the SHA-256 with the table at the top. A function can match while a string, a static or the function order around it is wrong; only the link shows that.
6. **Commit.** Make one commit per fix, and check that the file's match count did not drop.

## Known limitations

- **Untested at run time:** neither linked output has been run.
- **Matching does not recover the original text.** Several source forms can compile to the same code. Names, comments and some statement forms in the functions written from the disassembly are inferred.
- **Scoring correction:** until December 2026 `check.py` also counted scratch objects left by compiler experiments, which marked four engine functions as matching when they were not (`FillOutside_r`, `MakeTreePortals_r`, `FloodAreas`, `RB_SetGL2D`). It now scores only the objects that are linked.
- **Order and names fixed at link time:** the emission order of 35 engine objects and one `game.so` object, and the numbers of numbered locals (`name.1234`) in curl, `macosx_misc` and two `C.N` constants, come from link-time aids rather than the source.
- **Unverified reconstructions:**
  - `sys/osx/apple_bool.h` is an empty stand-in, because the original is not public.
  - Some inline template definitions were moved so that GCC accepts them, and Aspyr's actual fix is unknown.

## Credits

All trademarks and copyrights belong to their owners. This project is not affiliated with or endorsed by any of them.

- **Prey** (2006): Human Head Studios; published by 2K Games and 3D Realms. Mac OS X version by Aspyr Media.
- **Prey SDK**: Human Head Studios. Its code is used under the SDK's own licence (`EULA.Development Kit.rtf`). The releases are archived on the [duke4ever Prey files page](https://duke4ever.altervista.org/prey/files.html).
- **Doom 3**: id Software. Its source is released under the [GNU GPL v3](https://www.gnu.org/licenses/gpl-3.0.html) at [github.com/id-Software/DOOM-3](https://github.com/id-Software/DOOM-3).
- **PunkBuster**: Even Balance, Inc.
- **SecuROM**: Sony DADC. Its MD5 code is RSA Data Security's 1990 reference implementation; its loader's DES is Phil Karn's public-domain DES (1986), and its start code is Apple's Csu-58 ([apple-oss-distributions/Csu](https://github.com/apple-oss-distributions/Csu), APSL).
- **[libcurl](https://curl.se/)**: Daniel Stenberg and contributors.
- **[Ogg Vorbis](https://xiph.org/vorbis/)**: Xiph.Org Foundation.
- **[libjpeg](https://ijg.org/)**: the Independent JPEG Group.
- **[zlib](https://zlib.net/)**: Jean-loup Gailly and Mark Adler.
- **Apple GCC 4.0.1** ([source](https://github.com/apple-oss-distributions/gcc)), **Csu** and the **Mac OS X 10.4 SDK**: Apple Inc.
- **[LLVM](https://llvm.org/)**: the LLVM Project.
