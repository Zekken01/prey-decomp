# prey-decomp

A byte-matching decompilation of **Prey** (2006), version 1.2, as built for Mac OS X on Intel (i386) on 2006-12-07.

The source in this repository compiles, with the compiler Aspyr used, to the same machine code as the two original binaries, function by function:

- `PREY`, the engine.
- `game.so`, the game library.

## Status

| Binary | Functions byte-identical | Share of code bytes |
|---|---|---|
| `game.so` (game) | 12,169 / 12,169 (100%) | 100% |
| `PREY` (engine) | 7,511 / 7,688 (97.7%) | 90.2% |

- Every function in both binaries has source. None is left as a stub.
- The 177 engine functions that still differ are mostly compiler-state effects, not wrong logic. These include register choice, the order functions are emitted in a file, and the operand order of compares. See "Matching notes".
- The per-function scoreboard is `config/<binary>/status.txt`. Each line has the address, size, `MATCH` or `DIFF`, and the symbol.
- `tools/compare.py` also checks the string and float literals each function refers to.

## What you need

The original binaries are not in this repository. Take the i386 slices of `PREY` and `game.so` from a Mac copy of Prey 1.2. Put them at:

- `orig/PREY_i386`
- `orig/game_i386.so`

Toolchain (see `toolchain/README.md`):

- **Compiler:** Apple GCC 4.0.1, **build 5363** (Xcode 2.4), built from [Apple's published source](https://github.com/apple-oss-distributions/gcc) (tag `gcc-5363`) as an `i686-apple-darwin8` cross compiler. It runs in a WSL distro named `prey-decomp`.
  - Build 5363 matches functions that build 5341 does not.
  - Build 5367 matches about 4% fewer functions.
- **System headers:** the Mac OS X 10.4u SDK and GCC headers from the Xcode 2.4.1 image.
- **Assembler:** [LLVM](https://llvm.org/) (`clang --target=i386-apple-darwin8`).
- **Python 3 and `llvm-cxxfilt`** on Windows, for the tools.

## Sources

Code starts from published source wherever it exists. Everything else is written from the disassembly.

### Prey SDK

Human Head released two SDK builds in October 2006. Both are archived on the [duke4ever Prey files page](https://duke4ever.altervista.org/prey/files.html).

| Release | Archive | Used for |
|---|---|---|
| 2006-10-13 | `PREY_SDK_2006-10-13.zip` | All game code (`game/`, `Prey/`), `idLib`, and Prey's engine interface headers. Its `framework/licensee.h` says `ENGINE_VERSION "Prey 1.2"`, the same version as the binaries. |
| 2006-10-09 | `COLLISIONS_prey_sdk_2006-10-09.zip` | `cm/` only: Human Head's collision-model source. This first release shipped it by mistake; the 10-13 release removed it. The two releases have no other differences. |

### Doom 3 GPL source

id Software's [`DOOM-3`](https://github.com/id-Software/DOOM-3) release (GPL v3) is the base for the rest of the engine: `framework/`, `renderer/`, `sound/`, `ui/`, `sys/` and `tools/`. Prey forked from an earlier Doom 3, so these files were changed back wherever the binary shows Prey's older or Human Head's modified code. `config/PREY/doom3_copied.txt` lists the files taken from it.

### Third-party code

The engine links these libraries statically. They are built from their own source, at the versions the binary contains:

- [libcurl](https://curl.se/)
- [libogg and libvorbis](https://xiph.org/vorbis/)
- [libjpeg](https://ijg.org/)
- Apple's C runtime start files ([Csu](https://github.com/apple-oss-distributions/Csu))

### Written from the disassembly

These have no public source, so they were written from the disassembly:

- Human Head's engine additions: GUI window classes, game portals, mesh deforms, render demos and sound areas.
- The Mac system layer that Aspyr added.
- PunkBuster. Its SDK was not used.

The untouched source trees live under `upstream/` and are not committed.

## Layout

- `src/game/`: all source for both binaries, laid out like Prey's own tree.
  - `game/`, `Prey/`, `idLib/`: Prey SDK.
  - `cm/`: Prey SDK (first release).
  - `framework/`, `renderer/`, `sound/`, `ui/`, `sys/`, `tools/`: engine.
  - `punkbuster/`, `curl/`, `runtime/`: PunkBuster, libcurl and the C runtime start files.
- `config/<binary>/`, where `<binary>` is `PREY` or `game`:
  - `symbols.txt`: every function, with address, size, section and symbol.
  - `anchors.txt`: static-initialiser symbols, one per translation unit.
  - `build_list.txt`: the files the module compiles.
  - `flags_dirs.txt`: per-directory compiler flag files.
  - `status.txt`: the scoreboard.
  - `triage.txt`: the source tree each function was first expected to come from.
- `config/PREY/doom3_copied.txt`: engine files taken from Doom 3 GPL.
- `tools/`: the build, compare and analysis scripts (see "Tools").
- `toolchain/`: scripts that build the compiler and its debug variants.

### Comment markers in the source

- `MACPORT`: an edit needed to build the Windows-only SDK with GCC on the Mac, with the reason.
- `HUMANHEAD`: Prey-specific engine code, mostly written from the disassembly.
- `DECOMP`: a source form chosen only because it gives the original's code. The comment says why, for example declaration order or dead code that changes which SSA names the compiler reuses.

## Compiler settings

| Module | Flags file | Defines |
|---|---|---|
| `game.so` | `tools/flags.txt` | `MACOS_X __DOOM__ GAME_DLL HUMANHEAD NDEBUG` |
| `PREY` | `tools/flags_engine.txt` | `MACOS_X __DOOM_DLL__ ID_ENABLE_CURL=1 HUMANHEAD NDEBUG` |

Both modules share these flags: `-O3 -fomit-frame-pointer -march=prescott -mno-sse3 -mfpmath=sse -finline -finline-limit=1000 -fno-common -fpermissive -fvisibility-inlines-hidden`.

- `game.so` adds `-fPIC`; the engine adds `-mdynamic-no-pic`.
- The inline and `-fno-common` settings come from Doom 3's Mac Xcode projects.
- `-finline-limit=1000` beats 800, 1200 and 2000.
- The original C++ code has no SSE3 instructions, so SSE3 is off. Only libcurl and vorbis use it; they have their own flag files.

## Building and checking

One file, from Git Bash:

```
tools/one.sh engine renderer/tr_deform.cpp
python tools/compare.py build/engine/renderer/tr_deform.o orig/PREY_i386
```

A whole module, from PowerShell:

```
tools/build.ps1 game -Check
tools/build.ps1 engine -Check
```

`-Check` assembles every object and compares it with the original. It then writes the scoreboard to `config/<binary>/status.txt`.

Regenerate the symbol tables and triage from the originals:

```
python tools/split.py orig/PREY_i386 config/PREY
python tools/split.py orig/game_i386.so config/game
python tools/triage.py config/PREY upstream/doom3/neo upstream/prey-sdk/src
python tools/triage.py config/game upstream/prey-sdk/src upstream/doom3/neo
```

## Tools

Comparing:

- `one.sh engine|game <file> [symbol...]`: compile, assemble and compare one file (Git Bash).
- `compare.py <obj> <original> [symbol]`: byte-compare an object, with relocated bytes masked.
- `fdiff.py`, `ndiff.py <obj> <original> <symbol>`: diff one function's disassembly.
- `calltrace.py <obj> <original> <symbol>`: diff the order of calls and field reads.
- `check.py`, `progress.py`: score a whole module and write `status.txt`.
- `diffstats.py`: sort the remaining differences by kind.

Reading the original:

- `picdis.py <original> <symbol>`: disassemble one original function, with callee names.
- `vtable.py <binary> <class>`, `ptr.py <binary> <addr>...`: name vtable and pointer slots.
- `offsets.py [--engine] <header> <class>`: field offsets as the Mac compiler lays them out.
- `cvars.py`: recover cvar tables from the binary.

Searching for a matching source form:

- `ordmove.py`, `ordsearch.py`, `anneal.py`: try function definition orders, which set emission order.
- `flagtest.sh`, `sweep.ps1`: score files under other flag sets. `$env:CCBUILD` picks the compiler build.
- `peepscan.py`, `peep2.py`, `peepchain.py`, `trace.sh`: diagnose peephole scratch-register differences. They use the tracing compiler from `toolchain/06-trace-build.sh`.

## Matching notes

What the binaries showed about Prey's code:

- **Engine age:** Prey's engine forked before Doom 3 1.3.
  - No expansion-pack key.
  - No `renderEntity_t::xrayIndex`.
  - File timestamps are `unsigned int`.
  - The Mac build uses `draw_exp_stub.cpp`.
- **Removed or absent code:**
  - No Logitech LCD code on the Mac; `idGameLocal` has no LCD members.
  - No AltiVec or SSE SIMD classes in the i386 build; only `idSIMD_Generic`.
- **Class layouts checked against the binary:**
  - `idRenderSystemLocal`, `idRenderWorldLocal`, `idRenderEntityLocal`, `idMD5Mesh`.
  - The sound system, emitter and world classes.
  - `idSessionLocal`: a 0xe0-byte Human Head block at `0x18`; help, subtitle and save GUIs; no game-over GUI.
- **Tables recovered from the binary:** the cvar lists, the material `infoParms` table, sound-shader keywords and the server rate table.
- **SDK edits for the public release:** some lines marked `//HH rww SDK` were changed for the SDK release. Restoring the shipped form fixed whole files, for example `Matrix.h` in `Physics_AF`.

How Apple GCC 4.0 decides the details that still differ:

- **Emission order and scratch registers:** peephole2 picks scratch registers from a search position that carries over from one function to the next. So a function's registers depend on which function was emitted before it. Emission order follows the call graph and inlining decisions, not definition order. Moving a definition, or changing which inline helpers a function uses, can fix a whole file.
- **Compare and test operand order:** fold puts the operand with the lower SSA version first, and redoes this on every pass. A load before a call always gets the lower version. Fixes that worked:
  - a value written as a PHI, as in `hhHand::HandleWeapon`;
  - a parameter copied to a local first;
  - dead code that frees SSA names for later passes to reuse.
- **Stack slots:** stack locals are sorted by size, and equal sizes keep their declaration order. Reordering declarations fixes slot-only differences.
- **Loop form:** ivopts takes its candidates in SSA-version order. Freed names decide between count-up and count-down loops.

### Unverified decisions

- `sys/osx/apple_bool.h` is a reconstructed empty header. The original is not public.
- Some inline template definitions (`idEntityPtr`, `idScriptVariable::LinkTo`, `idHierarchy::GetPriorSiblingNode`) were moved below the declarations they need, so that GCC accepts them. The code is unchanged, but Aspyr's actual fix is unknown.
- Names of reconstructed Human Head fields that no symbol names are guesses. They are marked `UNVERIFIED` in the headers.

## Credits

This project builds on the work of others. All trademarks and copyrights belong to their owners.

- **Prey** (2006): developed by Human Head Studios, published by 2K Games and 3D Realms. The Mac OS X version is by Aspyr Media.
- **Prey SDK**: Human Head Studios. Its code is used under the SDK's own licence (`EULA.Development Kit.rtf` in the SDK).
- **Doom 3 GPL source**: id Software, released under the [GNU GPL v3](https://www.gnu.org/licenses/gpl-3.0.html) ([github.com/id-Software/DOOM-3](https://github.com/id-Software/DOOM-3)).
- **PunkBuster**: Even Balance, Inc.
- **[libcurl](https://curl.se/)**: Daniel Stenberg and contributors.
- **[Ogg Vorbis](https://xiph.org/vorbis/)** (libogg, libvorbis): Xiph.Org Foundation.
- **[libjpeg](https://ijg.org/)**: the Independent JPEG Group.
- **[zlib](https://zlib.net/)**: Jean-loup Gailly and Mark Adler.
- **Apple GCC 4.0.1** ([source](https://github.com/apple-oss-distributions/gcc)) **and the Mac OS X 10.4 SDK**: Apple Inc.
- **SDK archive**: the Prey SDK releases come from the [duke4ever Prey files page](https://duke4ever.altervista.org/prey/files.html).
