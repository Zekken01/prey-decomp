// HUMANHEAD: hhTabButtonWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "ButtonWindow_hh.h"
#include "TabButtonWindow_hh.h"
#include "TabControlWindow_hh.h"

void hhTabButtonWindow::CommonInit() {
	activeLeftMat = NULL;
	activeMiddleMat = NULL;
	activeRightMat = NULL;
	active = false;
	horizontal = false;
}

hhTabButtonWindow::~hhTabButtonWindow() {
}

hhTabControlWindow *hhTabButtonWindow::GetController( void ) {
	if ( !parent ) {
		return NULL;
	}
	return dynamic_cast<hhTabControlWindow *>( parent );
}

void hhTabButtonWindow::SetActive( bool b ) {
	active = b;
}

hhTabButtonWindow::hhTabButtonWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : hhButtonWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhTabButtonWindow::hhTabButtonWindow( idUserInterfaceLocal *g ) : hhButtonWindow( g ) {
	gui = g;
	CommonInit();
}

bool hhTabButtonWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "activeLeftMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		activeLeftMat = declManager->FindMaterial( str );
		activeLeftMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "activeRightMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		if ( str.Length() ) {
			activeRightMat = declManager->FindMaterial( str );
			activeRightMat->SetSort( SS_GUI );
		}
		return true;
	}
	if ( idStr::Icmp( _name, "activeMiddleMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		activeMiddleMat = declManager->FindMaterial( str );
		activeMiddleMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "activeColor" ) == 0 ) {
		ParseVec4( src, activeColor );
		return true;
	}
	if ( idStr::Icmp( _name, "horizontal" ) == 0 ) {
		horizontal = src->ParseBool();
		return true;
	}
	return hhButtonWindow::ParseInternalVar( _name, src );
}

bool hhTabButtonWindow::RunScript( int n ) {
	if ( n == ON_ACTION ) {
		hhTabControlWindow *controller = GetController();
		if ( controller ) {
			controller->HandleBuddyUpdate( this );
		}
	}
	return idWindow::RunScript( n );
}

void hhTabButtonWindow::DrawBackground( const idRectangle &drawRect ) {
	idWindow::DrawBackground( drawRect );

	const idMaterial *left = leftMat;
	const idMaterial *middle = middleMat;
	const idMaterial *right = rightMat;
	if ( active ) {
		if ( activeLeftMat ) {
			left = activeLeftMat;
		}
		if ( activeMiddleMat ) {
			middle = activeMiddleMat;
		}
		if ( activeRightMat ) {
			right = activeRightMat;
		}
	}

	idVec4 color = matColor;
	if ( hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() ) && !active ) {
		color = hoverMatColor;
	}

	if ( horizontal ) {
		float middleHeight = drawRect.h - edgeWidth * 2.0f;
		if ( middle ) {
			dc->DrawMaterial( drawRect.x, drawRect.y + edgeWidth, drawRect.w, middleHeight, middle, color );
		}
		if ( left ) {
			dc->DrawMaterial( drawRect.x, drawRect.y, drawRect.w, edgeWidth, left, color );
		}
		if ( right ) {
			dc->DrawMaterial( drawRect.x, drawRect.y + edgeWidth + middleHeight, drawRect.w, edgeWidth, right, color );
		} else if ( left ) {
			dc->DrawMaterial( drawRect.x, drawRect.y + edgeWidth + middleHeight, drawRect.w, -edgeWidth, left, color );
		}
	} else {
		float middleWidth = drawRect.w - edgeWidth * 2.0f;
		if ( middle ) {
			dc->DrawMaterial( drawRect.x + edgeWidth, drawRect.y, middleWidth, drawRect.h, middle, color );
		}
		if ( left ) {
			dc->DrawMaterial( drawRect.x, drawRect.y, edgeWidth, drawRect.h, left, color );
		}
		if ( right ) {
			dc->DrawMaterial( drawRect.x + edgeWidth + middleWidth, drawRect.y, edgeWidth, drawRect.h, right, color );
		} else if ( left ) {
			dc->DrawMaterial( drawRect.x + edgeWidth + middleWidth, drawRect.y, -edgeWidth, drawRect.h, left, color );
		}
	}

	if ( active ) {
		return;
	}

	hhTabControlWindow *controller = GetController();
	if ( controller ) {
		color = idVec4( controller->sepColor.x, controller->sepColor.y, controller->sepColor.z, controller->sepColor.w );
	} else {
		color = colorWhite;
	}
	if ( horizontal ) {
		dc->DrawFilledRect( drawRect.x + drawRect.w - 1.0f, drawRect.y, 1.0f, drawRect.h, color );
	} else {
		dc->DrawFilledRect( drawRect.x, drawRect.y + drawRect.h - 1.0f, drawRect.w, 1.0f, color );
	}
}

void hhTabButtonWindow::SetDefaults( void ) {
	backColor.Zero();
}

void hhTabButtonWindow::Redraw( float x, float y ) {
	hhTabControlWindow *controller = GetController();
	if ( controller ) {
		rect = controller->GetButtonRect( this );
		idWindow::Redraw( x, y );
	}
}

void hhTabButtonWindow::Draw( int time, float x, float y ) {
	idVec4 color = foreColor;
	if ( hover && !noEvents && Contains( gui->CursorX(), gui->CursorY() ) ) {
		color = hoverColor;
	} else {
		hover = false;
	}
	if ( flags & WIN_FOCUS ) {
		color = hoverColor;
	}
	if ( active ) {
		color = activeColor;
	}
	idWinVec4 oldColor = foreColor;
	foreColor = color;
	idWindow::Draw( time, x, y );
	foreColor = oldColor;
}
