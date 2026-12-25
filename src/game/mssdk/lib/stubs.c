/*
===========================================================================

Shapes of the functions dinput.def and dsound.def name. lib.exe reads their
decorated names from here; none of this is linked.

===========================================================================
*/
#include <windows.h>

HRESULT WINAPI DirectInputCreateA( HINSTANCE instance, DWORD version, void **directInput, void *outer ) {
	return 0;
}

HRESULT WINAPI DirectSoundCreate( const GUID *device, void **directSound, void *outer ) {
	return 0;
}
