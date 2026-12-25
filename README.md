# Prey (2006) decompilation: Mac 1.2

C++ source that compiles to the same machine code as **Prey** for Mac OS X (Human Head Studios, 2006; Intel build of version 1.2, Aspyr, 7 December 2006).

**Finished.** Both programs rebuild byte-identical to the originals.

| Binary | Role | Functions | Rebuilt file, SHA-256 |
|---|---|---|---|
| `game.so` | game library | 12,169 of 12,169 | `44aa7701ec304ff8…` |
| `PREY` | engine | 7,688 of 7,688 | `463d2d9d56374780…` |
| SecuROM (`__OINK` in `PREY`) | copy protection | 179 of 179 | part of `PREY` |

The Windows version 1.4 is on the branch [`windows-1.4`](https://github.com/Zekken01/prey-decomp/tree/windows-1.4).

## Building

You need your own copy of Prey for Mac, Windows with WSL 2, and Apple's Xcode 2.4.1 image for its SDK. The compiler, Apple GCC 4.0.1, is built from Apple's source. [`docs/BUILDING.md`](docs/BUILDING.md) explains the setup, the build and how to compare the result.

The repository holds source code only: no game data, no original binaries, no Apple software.

## Good to know

- The rebuilt programs have never been run, only compared.
- Function names come from the original's symbols. Names, comments and wording inside functions that exist only as machine code are ours.
- The linker takes some information from the original, such as the order of some functions. The code itself comes from this source.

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
