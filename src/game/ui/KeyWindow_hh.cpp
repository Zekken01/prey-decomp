// HUMANHEAD: hhKeyWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "KeyWindow_hh.h"

void hhKeyWindow::CommonInit() {
	downMat = NULL;
	hoverMat = NULL;
	key = "";
	bindWindow = NULL;
	titleWindow = NULL;
}

idWinVar *hhKeyWindow::GetWinVarByName( const char *_name, bool fixup, drawWin_t** owner ) {
	if ( idStr::Icmp( _name, "key" ) == 0 ) {
		return &key;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}


void hhKeyWindow::SetDefaults( void ) {
	idWindow::SetDefaults();
	matColor = idVec4( 0.8f, 0.8f, 0.8f, 1.0f );
	foreColor = colorWhite;
	textScale = 0.2f;
	textAlign = 1;
	textAligny = 2.0f;
	textShadow = 1;
	backGroundName = "guis/assets/help/key.tga";
	SetupBackground();
	downMat = declManager->FindMaterial( "guis/assets/help/keyhighlighted.tga" );
	downMat->SetSort( SS_GUI );
	hoverMat = declManager->FindMaterial( "guis/assets/help/keyhighlighted.tga" );
	hoverMat->SetSort( SS_GUI );
	borderColor = colorWhite;
	borderSize = 0.0f;
	ClearFlag( WIN_BORDER );
}

void hhKeyWindow::SetBinding( const char *binding ) {
	bindWindow = NULL;
	titleWindow = NULL;
}

void hhKeyWindow::SetTitleWindow( idWindow *win ) {
	titleWindow = win;
}

void hhKeyWindow::SetBindWindow( idWindow *win ) {
	bindWindow = win;
}

hhKeyWindow::hhKeyWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : idWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhKeyWindow::~hhKeyWindow() {
}

void hhKeyWindow::Draw( int time, float x, float y ) {
	idWindow::Draw( time, x, y );
}

bool hhKeyWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "pressedImage" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		downMat = declManager->FindMaterial( str );
		downMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "highlightImage" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		hoverMat = declManager->FindMaterial( str );
		hoverMat->SetSort( SS_GUI );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

void hhKeyWindow::PostParse( void ) {
	idWindow::PostParse();
	key.SetGuiInfo( gui->GetStateDict(), key );
	key.Update();
}


hhKeyWindow::hhKeyWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

void hhKeyWindow::SetMatColor( idVec4 color ) {
	matColor = color;
}

void hhKeyWindow::DrawBorderAndCaption( const idRectangle &drawRect ) {
	if ( idKeyInput::IsDown( idKeyInput::StringToKeyNum( key.GetName() ) ) ) {
		SetFlag( WIN_BORDER );
	} else {
		ClearFlag( WIN_BORDER );
	}
	idWindow::DrawBorderAndCaption( drawRect );
}

void hhKeyWindow::DrawBackground( const idRectangle &drawRect ) {
	const idMaterial *oldBackground = background;
	if ( idKeyInput::IsDown( idKeyInput::StringToKeyNum( key.GetName() ) ) && downMat ) {
		background = downMat;
	}
	if ( hoverMat ) {
		if ( bindWindow && bindWindow->IsReallyVisible() && bindWindow->Contains( gui->CursorX(), gui->CursorY() ) ) {
			background = hoverMat;
		}
		if ( titleWindow && titleWindow->IsReallyVisible() && titleWindow->Contains( gui->CursorX(), gui->CursorY() ) ) {
			background = hoverMat;
		}
	}
	idWindow::DrawBackground( drawRect );
	background = oldBackground;
}
