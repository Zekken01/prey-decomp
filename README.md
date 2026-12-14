# prey-decomp

Byte-matching decompilation of the Mac i386 build of Prey (2006), version 1.2, built 2006-12-07.

Goal: source that compiles, with the original compiler, to the same machine code as `PREY` (engine) and `game.so` (game), function by function.

## Source bases

| Tree | Covers | Local path (not committed) |
|---|---|---|
| Doom 3 GPL (`id-Software/DOOM-3`) | engine, `idlib` | `upstream/doom3/neo` |
| Prey SDK 1.2 (first commit of `themuffinator/OpenPrey-GameLibs`, `2a8b648`) | game, plus Prey's engine interface headers | `upstream/prey-sdk/src` |

The SDK's `framework/licensee.h` says `ENGINE_VERSION "Prey 1.2"`, the same version string as the Mac binary.

## Layout

- `orig/` — the original thin i386 Mach-O files, `PREY_i386` and `game_i386.so`. Supply your own; never committed.
- `config/<binary>/symbols.txt` — every function: address, size, section, symbol.
- `config/<binary>/anchors.txt` — static-initializer symbols in address order, one per translation unit.
- `config/<binary>/triage.txt` — every function with the tree its source can start from.
- `tools/` — see "Tools" below.
- `src/game/` — all source for both binaries, laid out as Prey's own tree had it: Prey SDK game code (`game/`, `Prey/`, `idLib/`), Doom 3 GPL engine code (`framework/`, `renderer/`, `sound/`, `ui/`, `cm/`, `sys/`), and code written from the disassembly (`punkbuster/`, Human Head additions). `MACPORT` comments mark port edits; `HUMANHEAD` marks Prey changes; `DECOMP-TODO` marks unfinished bodies.
- `src/engine/` — unused.
- `config/<binary>/build_list.txt` — files each module compiles.
- `config/<binary>/status.txt` — per-function scoreboard (`address size MATCH|DIFF|TODO name`).
- `config/PREY/doom3_copied.txt` — engine files taken from Doom 3 GPL.

## Regenerate

```
python tools/split.py orig/PREY_i386 config/PREY
python tools/split.py orig/game_i386.so config/game
python tools/triage.py config/PREY upstream/doom3/neo upstream/prey-sdk/src
python tools/triage.py config/game upstream/prey-sdk/src upstream/doom3/neo
```

`triage.py` needs `llvm-cxxfilt` on `PATH`.

## Triage result (by name only, before any matching)

| Origin | `PREY` functions | `PREY` bytes | `game.so` functions | `game.so` bytes |
|---|---|---|---|---|
| Doom 3 GPL | 75.1% | 87.5% | 0% | 0% |
| Prey SDK | 0.7% | 0.7% | 89.6% | 95.6% |
| Compiler-generated (static init and teardown) | 12.2% | 3.0% | 10.2% | 4.4% |
| Third party (vorbis, jpeg, roq, PunkBuster), Objective-C and runtime | 6.2% | 5.1% | 0.1% | 0% |
| No upstream source | 5.8% | 3.8% | 0% | 0% |

"No upstream source" in `PREY` is mostly Human Head's GUI window classes (`hhTabWindow`, `hhSplineWindow`, `hhKeyWindow`, and others) and render-demo code. Functions that exist upstream but were changed by Human Head still count under Doom 3 here; only byte comparison will separate them.

## Status

Scoreboard from the last full rescore (`config/<binary>/status.txt`). Fixes committed after it are not counted yet.

| | functions byte-identical | by bytes |
|---|---|---|
| `game.so` | 12,147 / 12,169 (99.8%) | 99.4% |
| `PREY` (engine) | 7,404 / 7,688 (96.3%) | 87.1% |

Not yet matching:
- `game.so`: 22 functions differ; every function has source.
- `PREY`: 284 functions differ; every function has source.
- `tools/compare.py` also checks the string and float literals each matching function refers to (absolute references and PIC pairs); set `CHECK_DATA=0` to skip.
- Many of the remaining differences are register choice only (see "Peephole scratch registers" below) or stack-slot order.

- **Compiler:** Apple GCC 4.0.1 **build 5363** (Xcode 2.4), not 5367: 5363 matches `ShortSwap`, 5341 does not, 5367 matches 4% fewer `idLib` functions.
- **Flags** (`tools/flags.txt`): `-O3 -fPIC -fomit-frame-pointer -march=prescott -mfpmath=sse -finline -finline-limit=1000 -fno-common -fpermissive`. The inline and `-fno-common` flags come from Doom 3's Mac `game.xcodeproj`. `-finline-limit=1000` beats 800, 1200 and 2000.
- **Defines:** `MACOS_X __DOOM__ GAME_DLL HUMANHEAD NDEBUG`.
- **Assembler:** LLVM (`clang --target=i386-apple-darwin8`); `check.py` adds the size suffix old GNU `as` assumed on `fistp`/`fist`/`fild`.
- **Sources:** `config/game/build_list.txt`, from the SDK's Visual Studio projects (Release), plus `idLib/bv/Frustum_gcc.cpp` as the SDK's SCons build does. All 285 compile.
- **Source port:** every edit to the SDK is marked `MACPORT` with its reason. Temporaries passed to non-const reference parameters use `MP_TEMP()` (`sys/osx/macport.h`), because the Mac binary keeps the reference signatures.
- **PunkBuster:** written from the disassembly only (`src/game/punkbuster/`); the PunkBuster SDK is not used.
- **Engine:** Doom 3 GPL source plus the SDK's engine headers; defines `MACOS_X __DOOM_DLL__ ID_ENABLE_CURL=1 HUMANHEAD NDEBUG`, flags in `tools/flags_engine.txt` (adds `-mdynamic-no-pic`). Human Head functions with no upstream source are written from the disassembly and marked `HUMANHEAD`; unfinished ones are marked `DECOMP-TODO`.

### What the Mac binary told us so far

- No `Sys_LGLCD_*` or `idSysLocal::LGLCD_*` symbols: the Logitech LCD code is Windows-only.
- No `idSIMD_AltiVec` or `idSIMD_SSE*` functions in the i386 build; only `idSIMD_Generic`.
- No `idLib::Error`: Prey's idLib predates that Doom 3 change.

- Sound shaders take classes by name (`SC_NORMAL`, `SC_VOICEDUCKER`, `SC_VOICE`, `SC_SPIRIT`, `SC_MUSIC`) and add `noportalflow`, `noreverb`, `jawflap`, `omniwhenclose`, `bleep` and `subtitle`/`subtitlecombat` lines.
- Save game info carries time played as a fourth token; the menu shows it as `saveGameTimePlayed`.
- Engine class layouts checked against the binary: `idSoundSystemLocal`, `idSoundEmitterLocal`, `idSoundWorldLocal`, `idRenderWorldLocal`, `idRenderSystemLocal` (4-byte field at `0xf0`, `ambientCubeImage` at `0x108`), `idMD5Mesh`, `idSessionLocal` (0xe0-byte Human Head block at `0x18`, `guiHelp`, `guiSubtitles`, `guiSave`; no `guiGameOver`, no expansion key; `msgRetIndex` before `msgRunning`).
- Cvar lists for the sound system and `Common.cpp`, and the material `infoParms` table, are recovered from the binary (`tools/cvars.py`).
- Prey's engine predates Doom 3 1.3: no xp key, no `renderEntity_t::xrayIndex`, timestamps are `unsigned int`, the Mac build uses `draw_exp_stub.cpp`.

### Unverified port decisions

- `sys/osx/apple_bool.h` is a reconstructed empty header; the original is not public.
- `idHierarchy<type>::GetPriorSiblingNode` and the `idEntityPtr` / `idScriptVariable::LinkTo` inline definitions were moved below the declarations they need. Code is unchanged, but Aspyr's actual fix is unknown.

## Tools

Run inside the WSL distro (`wsl -d prey-decomp -u root -- bash "/mnt/f/fuck around/prey-decomp/tools/<script>" ...`):

- `compile_all.sh <dir> [flags]` — compile every `.cpp` under `src/game/<dir>`, per-file error counts.
- `pilot.sh <file> <name> [flags]` — compile one file, list errors.
- `peek.sh <file> <mangled symbol> [flags]` — print one function's instructions.
- `peek_sweep.sh <file> <symbol> <reference.txt>` — try tuning flags against an original listing.

Run on Windows:

- `check.py <dir of .s> <original> [--list]` — assemble with LLVM and byte-compare every function.
- `compare.py <obj> <original> [symbol]` — byte-compare one object (relocated bytes masked).
- `fdiff.py <obj> <original> <symbol>` — side-by-side disassembly diff of one function.
- `progress.py <config dir> <check list> [--write]` — scoreboard; `--write` updates `config/<binary>/status.txt`.
- `one.sh engine|game <file> [symbol...]` (Git Bash) — compile, assemble and compare one file.
- `build.ps1 game|engine [-Check]` — build a whole module; `-Check` also scores it.
- `calltrace.py <obj> <original> <symbol>` — diff the order of calls and field reads.
- `picdis.py <original> <symbol>` — disassemble one original function with callee names.
- `offsets.py [--engine] <header> <class>` — field offsets as the Mac compiler lays them out.
- `vtable.py <binary> <class>`, `ptr.py <binary> <addr>...` — vtable slots and pointer slots by name.
- `flagtest.sh engine|game <file> "<flags>"` — score one file under a flag set.
- `sweep.ps1 <dir> <original> "<flags>" ...` — compare flag sets (`$env:CCBUILD` picks the compiler build).
- `srclist.py <vcproj> <config>` — source files a VS2005 project builds.

Full build and check of `game.so`:

```
$env:WSLENV="OUTDIR/p"; $env:OUTDIR="F:\fuck around\prey-decomp\build\game"
wsl -d prey-decomp -u root -- bash "/mnt/f/fuck around/prey-decomp/tools/compile_all.sh" config/game/build_list.txt <flags from tools/flags.txt>
python tools/check.py build/game orig/game_i386.so --list > build/game/_list.txt
python tools/progress.py config/game build/game/_list.txt --write
```

### Peephole scratch registers (search_ofs)

About a fifth of the differing functions differ only in the register of a
`movl MEM, %r; testl %r, %r` pair. GCC's i386 peephole2 "don't compare memory
with zero" takes `%r` from `peep2_find_free_register` (recog.c), which keeps a
function-static `search_ofs`. It carries over from one function to the next
for the whole translation unit. It indexes `reg_alloc_order`, which i386
fills as: 0 ax, 1 dx, 2 cx, 3 sp, 4-11 REX registers, 12 bx, 13 si, 14 di,
15 bp, 16-47 SSE/x87/MMX, 48-52 padded with ax.

So such a function can have the right source and still differ, because an
earlier function in the same file (in compile order, template instances
included) left a different state. Compile order is the call-graph postorder
of `cgraph_expand_all_functions`, seeded by the order functions are first
used in the source text, not by definition order.

- `toolchain/06-trace-build.sh` builds a copy of cc1plus at
  `/opt/build/gcc-5363t` that logs every pick (`PEEP2_TRACE`) and can force a
  function's starting state (`PEEP2_FORCE=mangled=ofs,...`). Diagnostic only.
- `tools/trace.sh <mod> <file> [force] [tag]` compiles with it.
- `tools/peepscan.py <mod> <file>` tries the 12 distinct starting states on
  every DIFF function of a file. A function that matches for some state has
  the right source.
- `tools/peep2.py` counts DIFF functions that match once these registers are
  masked, per object.

## Credits

This project builds on the work of others. All trademarks and copyrights belong to their owners.

- **Prey** (2006): developed by Human Head Studios, published by 2K Games and 3D Realms. Mac OS X version by Aspyr Media.
- **Prey SDK**: Human Head Studios. Its code is used under the SDK's own licence (`upstream/prey-sdk/EULA.Development Kit.rtf`).
- **Doom 3 GPL source**: id Software, released under the GNU GPL v3 (`github.com/id-Software/DOOM-3`).
- **PunkBuster**: Even Balance, Inc.
- **libcurl**: Daniel Stenberg and contributors.
- **Ogg Vorbis** (libogg, libvorbis): Xiph.Org Foundation.
- **libjpeg**: the Independent JPEG Group.
- **zlib**: Jean-loup Gailly and Mark Adler.
- **Apple GCC 4.0.1 and the Mac OS X 10.4 SDK**: Apple Inc.
