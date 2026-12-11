// HUMANHEAD: hhKeyBindWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "BindWindow.h"
#include "KeyBindWindow_hh.h"

void hhKeyBindWindow::CommonInit() {
	groupColor = colorWhite;
}

void hhKeyBindWindow::SetDefaults( void ) {
	idBindWindow::SetDefaults();
}

idWinVar *hhKeyBindWindow::GetWinVarByName( const char *_name, bool fixup, drawWin_t** owner ) {
	if ( idStr::Icmp( _name, "groupColor" ) == 0 ) {
		return &groupColor;
	}
	return idBindWindow::GetWinVarByName( _name, fixup, owner );
}

bool hhKeyBindWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "groupColor" ) == 0 ) {
		idVec4 color;
		ParseVec4( src, color );
		groupColor = color;
		return true;
	}
	return idBindWindow::ParseInternalVar( _name, src );
}

hhKeyBindWindow::hhKeyBindWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : idBindWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhKeyBindWindow::hhKeyBindWindow( idUserInterfaceLocal *g ) : idBindWindow( g ) {
	gui = g;
	CommonInit();
}

hhKeyBindWindow::~hhKeyBindWindow() {
}
