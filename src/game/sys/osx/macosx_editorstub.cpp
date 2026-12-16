/*
===========================================================================
DECOMP: the Mac engine links one C++ file between macosx_callstack.o and
macosx_guids.o whose only function is this empty EditorPrintConsole; its
static initializer (from the idLib headers) is named after it. The file's
name is not in the binary; this one is made up.
===========================================================================
*/

#include "../../idlib/precompiled.h"
#pragma hdrstop

void EditorPrintConsole( const char *text ) {
}
