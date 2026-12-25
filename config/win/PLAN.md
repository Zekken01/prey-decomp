# Plan for the Windows 1.4 decompilation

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

`gamex86.dll` of 20 September 2007, from `base/game03.pk4`. 97.2% of its code matches, addresses included
(24 December 2026).

    python tools/win/cc.py src/game src/game/2005idlib.vcproj build/win/idlib sp1
    python tools/win/cc.py src/game src/game/2005game.vcproj build/win/game sp1
    python tools/win/check.py orig/gamex86_2007-09-20.dll build/check07.txt build/win/game build/win/idlib <msvc>/lib/libcmt.lib <msvc>/lib/libcpmt.lib

Open, largest first:

- Functions that differ only in the order of operands or instructions: `hhPlayer::Killed` (one addition),
  `hhAIVehicleInterface::RetrievePilotInput`, `hhPod` and `hhSphere::GetPhysicsToVisualTransform`,
  `hhUtils::ProjectOntoScreen`, `idMultiplayerGame::Draw`.
- `hhPlayer::UpdateHud`, `idGameLocal::SpawnPlayer` and `idAnimManager::PrintMemInfo` match without debug
  information and do not with it. The cause is not known.
- Not looked at yet: `hhGravitySwitch::Event_PostSpawn`, `idModelExport::ConvertMayaToMD5`,
  `hhAnim::InitFrameCommandEvent`, `idParser::ReadToken`, part of `idSIMD_SSE::DeriveTangents`.
- The original's idLib calls `new[]` and `delete[]` where our objects call `new` and `delete`.
- Start-up functions of static objects whose order in the original is not settled, and 15 KB of the C runtime.

## Order of work

1. Close the list above, then link the library and compare it with the original.
2. A Windows source tree for the engine on this branch: the Mac engine source, plus the editors and `sys/win32`
   from Doom 3's GPL release, plus `sys/stub` for the server.
3. Dedicated server. It is the smaller engine, with `ID_DEDICATED` defined.
4. Client.
5. Links that are byte-identical to the originals.

First measurement of the engine, with the unedited Mac source, the Prey SDK's idLib, the C runtime, MFC and the
Doom 3 editors: 63.9% of the server's code and 60.8% of the client's are found, addresses not checked.

## References

- `prey-sdk`: Prey SDK, September 2006 sources, with the Visual Studio 2005 projects.
- Doom 3 GPL release: the engine Prey started from, with the editors, the Windows layer and the dedicated server.
- Mac 1.2 decompilation, branch `mac-1.2`: names and Human Head's engine code.
- Linux 1.4 game library: names of about 11,000 functions. The Linux engine files are stripped and give no names.
- Xbox 360 decompilation: Human Head's code already written for a Microsoft compiler.
