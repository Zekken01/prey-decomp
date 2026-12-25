// message.cpp
//
// HUMANHEAD: name, place and contents UNVERIFIED. The originals were linked with a C++ file of which nothing is left,
// and the import table of the server shows that something after sys/win32 called MessageBox without being used itself.

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "../sys/win32/win_local.h"

/*
================
Sys_ShowMessage
================
*/
void Sys_ShowMessage( const char *text, const char *title ) {
	MessageBox( NULL, text, title, MB_OK );
}
