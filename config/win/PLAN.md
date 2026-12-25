# How the Windows 1.4 programs were decompiled

All three are finished; every one rebuilds byte-identical. This file keeps what had to be found out.

## The originals

- `gamex86.dll` is the SDK's source with few changes: double-byte text in `idLexer`, a flag set while menus and the HUD
  are drawn, and vomiters that no longer spawn movables. The installation also has an older one of September 2006 in
  `base/game00.pk4`, which the newer one replaces. It is not a target.
- Steam's `prey.exe` is encrypted. The 1.4 patch for the CD version contains the same file without encryption.
- About 90% of the server's functions are the same as in the client, addresses aside (`tools/win/overlap.py`).
- None of them was built with link-time code generation.

## Compiler

Visual C++ 2005 Service Pack 1 (14.00.50727.762) for all three targets. The server names the Service Pack 1 libraries
in its strings. For the game library of 2007, the same sources gave 92.4% of the code with it and 72.0% with the
first release of Visual C++ 2005.

Flags are those of the Release configuration in the Prey SDK's `2005game.vcproj` and `2005idlib.vcproj`:
`/O2 /Ob2 /Oi /Ot /Oy /GF /MT /GS- /Gy /GR /EHsc /Zc:forScope /Zi`. `tools/win/cc.py` uses `/Z7` instead of `/Zi`:
same code, no shared `.pdb`. Leaving the debug information out changes functions with aligned variables.

The project uses three precompiled headers (`game`, `prey` and one for `TypeInfo.cpp`). `tools/win/cc.py` reads them
from the project file.

## Game library

`gamex86.dll` of 20 September 2007, from `base/game03.pk4`. **Done on 25 December 2026: it links byte-identical.**

    python tools/win/cc.py src/game src/game/2005idlib.vcproj build/win/idlib sp1
    python tools/win/cc.py src/game src/game/2005game.vcproj build/win/game sp1
    python tools/win/link.py build/win/game build/win/idlib build/win/link/gamex86.dll orig/gamex86_2007-09-20.dll

What it took beyond the code itself, all of which will matter for the engine too:

- The order of instructions depends on how many names the compiler has seen before a function, so the headers and the
  precompiled headers have to be exactly the original's. The project was built without `_D3SDK`, and the prey files
  use a precompiled header through `prey_local.h`.
- Headers the engine shares with the game library must not declare anything new for it: one more function name changes
  which copies the linker keeps. Such lines stand in `#ifndef GAME_DLL`.
- idLib was built with the MFC headers in view. It then calls `operator new[]` where it otherwise calls `new`.
- The linker's choice between identical functions depends on every section of every object, dropped ones included.

### How the linker folds identical functions

link.exe of Service Pack 1 with `/OPT:ICF` sorts the COMDAT sections of each output group (`.text`, `.text$x`, `.rdata`,
...) with `qsort`. The first of a run of equal sections is kept. The sort keys, in this order:

1. sections nothing refers to come last;
2. number of relocations, then size;
3. a hash, CRC-32 over the relocations: offset and type, then the hash of the target if it is a COMDAT section, else
   the target's **module number and section number**. For every group after the first, the module and section number of
   the kept copy is added for targets in earlier groups;
4. the checksum of the contents.

`qsort` is not stable, so which of several equal sections comes first depends on all other entries. One more function
in a library file, even if it is dropped, moves the choice in hundreds of places. That also makes it possible to work
backwards: from the kept copies in the original one can tell where a dropped function was and what it consisted of.
This is how the stand-in `DoubleByteShare` in `Lexer.cpp` was found: exactly one function, between the constructors and
the destructor, six sections, one local object with a destructor. The size of `.reloc`, computed before anything is
dropped, adds that it held five addresses.

## Order of work

1. Game library: done.
2. A Windows source tree for the engine on this branch: the Mac engine source, plus the editors and `sys/win32`
   from Doom 3's GPL release, plus `sys/stub` for the server.
3. Dedicated server, the smaller engine, with `ID_DEDICATED` defined: done.
4. Client: done.
5. Links that are byte-identical to the originals: done.

## Engine

**Done on 25 December 2026: the server and the client link byte-identical.** The commands are in the README. To compare
object files with an original without linking:

    python tools/win/cc.py src/game src/game/2005idlib.vcproj build/win/idlib_eng sp1 "" engine
    python tools/win/ccengine.py server build/win/server
    python tools/win/check.py orig/PREYDed.exe build/chk_server.txt build/win/server build/win/idlib_eng <msvc>/atlmfc/lib/nafxcw.lib <msvc>/lib/libcmt.lib <msvc>/lib/libcpmt.lib

- The engine's idLib is the SDK's, without the double-byte text of the game library (`DOUBLE_BYTE_TEXT`).
- curl is version 7.11.1 from Doom 3's GPL release, where the Mac version has 7.15.0. It was built with the settings
  of Doom 3's `curllib.vcproj`: `/Ob1`, and `/GS` left on.
- `_ENABLE_GOLD_` is defined, one of the switches that "build automation" sets in `BuildDefines.h`. It turns the
  console lock on, which adds a field to `idSessionLocal`.
- `tools/win/pair.py` pairs functions that do not match with the unclaimed code of the original.
- Ogg Vorbis and the JPEG library match with the engine's own settings.
- PunkBuster's glue code is Even Balance's SDK with the changes the binaries show. The server has only the server half:
  every call into the client half is left out with `ID_DEDICATED`. All of it matches.
- The Logitech keyboard display code (`Sys_LGLCD_*`) and the sound card driver check are only in the Windows version
  (`sys/win32/win_main.cpp`). Logitech's own small library behind it was made with an
  older compiler and is kept in assembly, `sys/win32/lglcd/lglcd.asm`.
- The server ends `StartSound` early, has no EAX in `MixLoop`, and no PunkBuster client in the menus (`ID_DEDICATED`).
- Human Head's in-game profiler (`hhProfiler`, `g_profiler`) is in the Windows engine and was compiled out on the Mac.
  It is written in `preyengine/profiler.cpp`.

## References

- `prey-sdk`: Prey SDK, September 2006 sources, with the Visual Studio 2005 projects.
- Doom 3 GPL release: the engine Prey started from, with the editors, the Windows layer and the dedicated server.
- Mac 1.2 decompilation, branch `mac-1.2`: names and Human Head's engine code.
- Linux 1.4 game library: names of about 11,000 functions. The Linux engine files are stripped and give no names.
- Xbox 360 decompilation: Human Head's code already written for a Microsoft compiler.
- Which registers and stack slots the compiler picks depends in places on how many names it has seen, modulo 64. The
  engine is compiled with a precompiled header as in Doom 3's project, plus a number of empty declarations that makes up
  for the names our headers have too many. See `HEADER_NAMES` in `tools/win/ccengine.py`.
- `config/win/engine_files.txt` is in link order, derived from the originals. Both programs agree on one order.
- The client was linked with an MFC library Human Head had compiled themselves, from the first release of Visual C++
  2005. `tools/win/mfc.py` puts the same library together. The server has Service Pack 1's. Compiler and C library are
  Service Pack 1's in both.
- The "Rich" header of the originals counts the objects by the tool that made them. It showed that
  two C++ files of the client and two objects of both programs are missing here, of which nothing else is left.
- The compiler knows what the functions of the same file do with their arguments, and orders loads and stores by it.
  `Tris_ToLWO` only matches in a file of its own, without the functions of the exporter in view.
- Operand order follows counters. Locals count, used or not, in steps of 8. Values that survive optimisation count
  modulo 4, wherever in the function they are. What stands before an expression counts, too, such as a value that is
  copied to a variable before a function gets it. The last function, `DrawStretchPic`, came out when the quad was moved
  and copied by two small inline functions.
- Stack slots follow scope: a variable declared inside the cases that use it gets other slots than one shared by them.
- The compiler writes functions in the order of the source, but puts off one that uses an inline function it has not
  come to yet, until after that one. So the originals' order tells where a function stood, and whether it used an inline
  function even if nothing of that is left in the code. Constructors the compiler makes itself stand where they are first
  needed.
- Variables without a value come first in an object, last one first, then those set to zero in the order of the source.
- MFC is compiled with a precompiled header and without debug information. `nafxcw.lib` is named before `lgLcd.lib`.

### Linking the engine

DirectX's `dinput.lib`, `dsound.lib` and `dxguid.lib`, Creative's `eaxguid.lib` and Logitech's library are not part of the
compiler. The parts the game uses are rebuilt from `mssdk/lib`, `openal/eaxguid.c` and `sys/win32/lglcd/lglcd.asm`.

What the originals dropped cannot be known, so the linker's choice among identical functions cannot be reproduced by
giving it the same input. `tools/win/fold.py` directs all references to the copy the original kept, as listed in
`config/win/fold_server.txt` and `fold_client.txt`. The same lists move the few functions the source cannot place.

The import tables tell in which order the originals' libraries were searched, and which functions dropped code called.
The linker sorts imports by library with `qsort`, so the slots also depend on imports that were dropped again: that is how
a call in one MFC file showed up that the original did not have.

- In the client's project `tools/compilers/aas/BrushBSP.cpp` made the precompiled header, not `idlib/precompiled.cpp`.
  Its object holds the inline functions of MFC.
- The client is linked with `/LARGEADDRESSAWARE`, the server is not.
- `linkeng.py` writes what no input gives: the link time, the identifier of the `.pdb` file, the size of the relocations
  (the linker makes room for those of functions it folds later) and the place of one entry in the "Rich" header.
