# Prey (2006) decompilation: Windows 1.4

C++ source that compiles to the same machine code as the last Windows release of **Prey** (Human Head Studios, 2006), version 1.4 of November 2007.

**In progress.**

| Binary | Role | State |
|---|---|---|
| `gamex86.dll` | game library | **finished: rebuilds byte-identical**, SHA-256 `74d436d376ba1447…` |
| `PREYDed.exe` | dedicated server | **98.8%** of the code bytes match; of the engine's own functions, three are left |
| `prey.exe` | client, with the level editor | **99.2%** of the code bytes match; the same three functions are left |

A function counts as matching if its bytes are the same and everything it refers to is in the right place. The server and the client link, but not byte-identically yet. The server's code section already has the original's size and layout.

It starts from the finished Mac version 1.2 on the branch [`mac-1.2`](https://github.com/Zekken01/prey-decomp/tree/mac-1.2), the Prey SDK and Doom 3's GPL source.

## Building

You need:

- your own copy of Prey 1.4; [`config/win/originals.txt`](config/win/originals.txt) lists the files and their hashes
- Visual C++ 2005 Service Pack 1 (14.00.50727.762) in `../toolchains/msvc80-sp1`, or wherever `PREY_MSVC` points
- the DirectX SDK of June 2010 and Python 3

Build the game library and compare it with the original:

```
python tools/win/cc.py src/game src/game/2005idlib.vcproj build/win/idlib sp1
python tools/win/cc.py src/game src/game/2005game.vcproj build/win/game sp1
python tools/win/link.py build/win/game build/win/idlib build/win/link/gamex86.dll orig/gamex86_2007-09-20.dll
```

[`config/win/PLAN.md`](config/win/PLAN.md) has the engine's build steps, what is known about the originals and what is left.

The repository holds source code only: no game data and no original binaries.

## Good to know

- The Windows files have no function names. Names come from the Mac version and from the Linux 1.4 game library.
- Some code is a stand-in for something the original linker dropped, with names and contents that are not known: the function `DoubleByteShare` in `idLib/Lexer.cpp`, and the files `sound/snd_ogg.cpp` and `preyengine/message.cpp`.
- Which of several identical functions the original kept, and where a few functions stand, cannot be told from source. [`config/win/fold_server.txt`](config/win/fold_server.txt) lists it for the server, and the link follows the list.
- The scripts in `tools/` and `toolchain/` outside `tools/win/` belong to the Mac version and do not work on this branch.

## Credits

All trademarks and copyrights belong to their owners. This project is not affiliated with or endorsed by any of them.

- **Prey** (2006): Human Head Studios; published by 2K Games and 3D Realms.
- **Prey SDK**: Human Head Studios. Its code is used under the SDK's own licence (`EULA.Development Kit.rtf`). The releases are archived on the [duke4ever Prey files page](https://duke4ever.altervista.org/prey/files.html).
- **Doom 3**: id Software. Its source is released under the [GNU GPL v3](https://www.gnu.org/licenses/gpl-3.0.html) at [github.com/id-Software/DOOM-3](https://github.com/id-Software/DOOM-3).
- **PunkBuster**: Even Balance, Inc.
- **[libcurl](https://curl.se/)**: Daniel Stenberg and contributors.
- **[Ogg Vorbis](https://xiph.org/vorbis/)**: Xiph.Org Foundation.
- **[libjpeg](https://ijg.org/)**: the Independent JPEG Group.
- **[zlib](https://zlib.net/)**: Jean-loup Gailly and Mark Adler.
- **[LLVM](https://llvm.org/)**: the LLVM Project.
