// RenderWorld_misc.cpp
//
// HUMANHEAD: name UNVERIFIED. The original has this function between those of RenderWorld_load.cpp and
// RenderWorld_portals.cpp, and its caller in the latter does not know which registers it leaves alone.

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "tr_local.h"

/*
================
idRenderWorldLocal::SetValidSoundArea
================
*/
void idRenderWorldLocal::SetValidSoundArea( int area ) {
	validSoundAreas[area >> 3] |= 1 << ( area & 7 );
}
