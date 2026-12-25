// win_message.cpp
//
// HUMANHEAD: name, place and contents UNVERIFIED. The originals were linked with a C++ file of which nothing is left,
// and the import tables of both programs show that something between sys/win32 and the AAS compiler called MessageBox
// without being used itself.

#include "../../idlib/precompiled.h"
#pragma hdrstop

#include "win_local.h"

/*
================
Sys_ShowMessage
================
*/
void Sys_ShowMessage( const char *text, const char *title ) {
	MessageBox( NULL, text, title, MB_OK );
}
