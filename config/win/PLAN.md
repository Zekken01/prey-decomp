# Plan for the Windows 1.4 decompilation

## Compilers

| Version | Used for | Evidence |
|---|---|---|
| Visual C++ 2005, 14.00.50727.42 | `gamex86.dll` of 18 September 2006 | 92.5% of the code found with it, 71.7% with Service Pack 1 (same sources) |
| Visual C++ 2005 Service Pack 1, 14.00.50727.762 | `gamex86.dll` of 20 September 2007 | 92.4% of the code found with it, 72.0% with the first release (same sources) |
| Service Pack 1 | `PREYDed.exe`, `prey.exe` | paths of the Service Pack 1 libraries in the server; first builds match |

Flags are those of the Release configuration in the Prey SDK's `2005game.vcproj` and `2005idlib.vcproj`:
`/O2 /Ob2 /Oi /Ot /Oy /GF /MT /GS- /Gy /GR /EHsc /Zc:forScope`. No link-time code generation.

The project uses three precompiled headers (`game`, `prey` and one for `TypeInfo.cpp`). `tools/win/cc.py` reads them from the project file.

## First measurement, 24 December 2026

Unedited sources, fields filled in by the linker left out, 16-byte alignment required:

| Original | Sources tried | Code found |
|---|---|---|
| `gamex86.dll` 2006 | Prey SDK, C runtime | 94.1% |
| `gamex86.dll` 2007 | Prey SDK, C runtime | 94.0% |
| `PREYDed.exe` | Mac engine, Prey SDK idLib, C runtime, MFC, Doom 3 editors | 63.9% |
| `prey.exe` | the same | 60.8% |

These numbers say how good the starting point is. They are not a count of matched functions: where calls and data
references point is not checked yet, and short functions can be found in the wrong place.

## Order of work

1. Game library, 2006 build. The SDK is dated a few days before it. About 100 places are open, most of them in the
   C runtime and in the SSE code of idLib, which is assembly.
2. Game library, 2007 build. Same source, other compiler; find the few real differences.
3. A Windows source tree for the engine on this branch: the Mac engine source, plus the editors and `sys/win32`
   from Doom 3's GPL release, plus `sys/stub` for the server.
4. Dedicated server. It is the smaller engine, with `ID_DEDICATED` defined. That is not yet done in the measurement above.
5. Client.
6. Links that are byte-identical to the originals.

A function counts as matched once its code and every address in it agree with the original.

## References

- `prey-sdk`: Prey SDK, September 2006 sources, with the Visual Studio 2005 projects.
- Doom 3 GPL release: the engine Prey started from, with the editors, the Windows layer and the dedicated server.
- Mac 1.2 decompilation, branch `mac-1.2`: names and Human Head's engine code.
- Linux 1.4 game library: names of about 11,000 functions. The Linux engine files are stripped and give no names.
- Xbox 360 decompilation: Human Head's code already written for a Microsoft compiler.
