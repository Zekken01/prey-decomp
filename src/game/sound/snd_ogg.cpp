// snd_ogg.cpp
//
// HUMANHEAD: name and contents UNVERIFIED. The originals were linked with a C++ file here, between snd_world.cpp and
// the Ogg Vorbis library, of which nothing is left but the string "OggS": no code of it was used.

#include "../idlib/precompiled.h"
#pragma hdrstop

/*
================
Sound_IsOgg
================
*/
bool Sound_IsOgg( const byte *data ) {
	return memcmp( data, "OggS", 4 ) == 0;
}
