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
- `tools/` — `macho.py` (reader), `split.py`, `triage.py`.
- `src/game/` — Prey SDK source, ported to compile with Apple GCC (`MACPORT` comments mark every change).
- `src/engine/` — empty so far.

## Regenerate

```
python tools/split.py orig/PREY_i386 config/PREY
python tools/split.py orig/game_i386.so config/game
python tools/triage.py config/PREY upstream/doom3/neo upstream/prey-sdk/src
python tools/triage.py config/game upstream/prey-sdk/src upstream/doom3/neo
```

`triage.py` needs `llvm-cxxfilt` on `PATH`.

## Triage result (by name only; nothing is byte-matched yet)

| Origin | `PREY` functions | `PREY` bytes | `game.so` functions | `game.so` bytes |
|---|---|---|---|---|
| Doom 3 GPL | 75.1% | 87.5% | 0% | 0% |
| Prey SDK | 0.7% | 0.7% | 89.6% | 95.6% |
| Compiler-generated (static init and teardown) | 12.2% | 3.0% | 10.2% | 4.4% |
| Third party (vorbis, jpeg, roq, PunkBuster), Objective-C and runtime | 6.2% | 5.1% | 0.1% | 0% |
| No upstream source | 5.8% | 3.8% | 0% | 0% |

"No upstream source" in `PREY` is mostly Human Head's GUI window classes (`hhTabWindow`, `hhSplineWindow`, `hhKeyWindow`, and others) and render-demo code. Functions that exist upstream but were changed by Human Head still count under Doom 3 here; only byte comparison will separate them.

## Status

- **Toolchain:** Apple GCC 4.0.1 build 5367 `cc1plus`, cross-built; true Xcode 2.4.1 `MacOSX10.4u.sdk`. See `toolchain/README.md`.
- **Source port:** `src/game` is the Prey SDK plus the edits needed to compile under GCC on Mac. Every edit is marked `MACPORT` with its reason. All 56 `idLib` files compile clean. `game/` and `Prey/` have not been attempted.
- **First match:** `idStr::Icmp` (`idLib/Str.cpp`) compiles to the same 40 instructions as the original in `game_i386.so` with `-O3 -fPIC -fomit-frame-pointer -mtune=prescott`. This is an instruction-text comparison of one function, not a byte comparison; `-mtune=pentium4`, `-mtune=nocona` and `-march=prescott` tie on this function.
- **Defines in use:** `MACOS_X __DOOM__ GAME_DLL HUMANHEAD NDEBUG` (from the SDK's Visual Studio project, minus the Windows ones and `_D3SDK`).

### What the Mac binary told us so far

- No `Sys_LGLCD_*` or `idSysLocal::LGLCD_*` symbols: the Logitech LCD code is Windows-only.
- No `idSIMD_AltiVec` or `idSIMD_SSE*` functions in the i386 build; only `idSIMD_Generic`.
- No `idLib::Error`: Prey's idLib predates that Doom 3 change.

### Unverified port decisions

- `idGameLocal::logitechLCDButtonsLast` is kept as a 4-byte member on Mac. Check against field offsets in the binary.
- `sys/osx/apple_bool.h` is a reconstructed empty header; the original is not public.
- `idHierarchy<type>::GetPriorSiblingNode` and the `idEntityPtr` / `idScriptVariable::LinkTo` inline definitions were moved below the declarations they need. Code is unchanged, but Aspyr's actual fix is unknown.

## Tools added for the port

Run inside the WSL distro (`wsl -d prey-decomp -u root -- bash "/mnt/f/fuck around/prey-decomp/tools/<script>" ...`):

- `compile_all.sh <dir> [flags]` — compile every `.cpp` under `src/game/<dir>`, per-file error counts.
- `pilot.sh <file> <name> [flags]` — compile one file, list errors.
- `peek.sh <file> <mangled symbol> [flags]` — print one function's instructions.
- `peek_sweep.sh <file> <symbol> <reference.txt>` — try tuning flags against an original listing.

## Licences

Doom 3 code is GPLv3. The Prey SDK is under its own EULA (`upstream/prey-sdk/EULA.Development Kit.rtf`), which is not GPL-compatible. Human Head's engine changes and PunkBuster were never released. Decide how to handle this before publishing anything.
