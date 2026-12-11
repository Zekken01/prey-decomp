// HUMANHEAD: hhButtonWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "ButtonWindow_hh.h"

void hhButtonWindow::CommonInit() {
	leftMat = NULL;
	middleMat = NULL;
	rightMat = NULL;
	leftHoverMat = NULL;
	middleHoverMat = NULL;
	rightHoverMat = NULL;
	hoverMatColor = colorWhite;
	hoverBorderColor = borderColor;
}

hhButtonWindow::hhButtonWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : idWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhButtonWindow::hhButtonWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

hhButtonWindow::~hhButtonWindow() {
}

void hhButtonWindow::SetDefaults( void ) {
	idWindow::SetDefaults();
	edgeWidth = 12;
}

idWinVar *hhButtonWindow::GetWinVarByName( const char *_name, bool fixup, drawWin_t** owner ) {
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		return &hoverMatColor;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

bool hhButtonWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "edgeWidth" ) == 0 ) {
		edgeWidth = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "leftMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		leftMat = declManager->FindMaterial( str );
		leftMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "middleMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		middleMat = declManager->FindMaterial( str );
		middleMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "rightMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		if ( str.Length() ) {
			rightMat = declManager->FindMaterial( str );
			rightMat->SetSort( SS_GUI );
		}
		return true;
	}
	if ( idStr::Icmp( _name, "leftHoverMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		leftHoverMat = declManager->FindMaterial( str );
		leftHoverMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "middleHoverMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		middleHoverMat = declManager->FindMaterial( str );
		middleHoverMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "rightHoverMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		if ( str.Length() ) {
			rightHoverMat = declManager->FindMaterial( str );
			rightHoverMat->SetSort( SS_GUI );
		}
		return true;
	}
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		idVec4 color;
		ParseVec4( src, color );
		hoverMatColor = color;
		return true;
	}
	if ( idStr::Icmp( _name, "hoverBorderColor" ) == 0 ) {
		ParseVec4( src, hoverBorderColor );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

void hhButtonWindow::Draw( int time, float x, float y ) {
	idVec4 color = foreColor;
	if ( hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() ) ) {
		color = hoverColor;
	} else {
		hover = false;
	}
	if ( flags & WIN_FOCUS ) {
		color = hoverColor;
	}
	idWinVec4 oldColor = foreColor;
	foreColor = color;
	idWindow::Draw( time, x, y );
	foreColor = oldColor;
}

void hhButtonWindow::DrawBackground( const idRectangle &drawRect ) {
	float middleWidth = drawRect.w - edgeWidth * 2.0f;
	const idMaterial *left = leftMat;
	const idMaterial *middle = middleMat;
	const idMaterial *right = rightMat;
	idVec4 color = matColor;

	if ( hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() ) ) {
		color = hoverMatColor;
		if ( leftHoverMat ) {
			left = leftHoverMat;
		}
		if ( middleHoverMat ) {
			middle = middleHoverMat;
		}
		if ( rightHoverMat ) {
			right = rightHoverMat;
		}
	}

	if ( backColor.w() ) {
		dc->DrawFilledRect( drawRect.x, drawRect.y, drawRect.w, drawRect.h, backColor );
	}

	if ( background && color.w ) {
		float scalex, scaley;
		if ( flags & WIN_NATURALMAT ) {
			scalex = drawRect.w / background->GetImageWidth();
			scaley = drawRect.h / background->GetImageHeight();
		} else {
			scalex = matScalex;
			scaley = matScaley;
		}
		dc->DrawMaterial( drawRect.x, drawRect.y, drawRect.w, drawRect.h, background, color, scalex, scaley );
	}

	if ( middle ) {
		dc->DrawMaterial( drawRect.x + edgeWidth, drawRect.y, middleWidth, drawRect.h, middle, color );
	}
	if ( left ) {
		dc->DrawMaterial( drawRect.x, drawRect.y, edgeWidth, drawRect.h, left, color );
	}
	if ( right ) {
		dc->DrawMaterial( drawRect.x + edgeWidth + middleWidth, drawRect.y, edgeWidth, drawRect.h, right, color );
	} else if ( left ) {
		// no right edge: draw the left edge mirrored
		dc->DrawMaterial( drawRect.x + edgeWidth + middleWidth, drawRect.y, -edgeWidth, drawRect.h, left, color );
	}
}

void hhButtonWindow::DrawBorderAndCaption( const idRectangle &drawRect ) {
	idVec4 color = borderColor;
	if ( hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() ) ) {
		color = hoverBorderColor;
	}
	if ( flags & WIN_BORDER && borderSize && color.w ) {
		dc->DrawRect( drawRect.x, drawRect.y, drawRect.w, drawRect.h, borderSize, color );
	}
}
