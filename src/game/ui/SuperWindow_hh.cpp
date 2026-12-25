// HUMANHEAD: hhSuperWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "SuperWindow_hh.h"

void hhSuperWindow::CommonInit() {
	cornerMat = NULL;
	leftMat = NULL;
	topMat = NULL;
	cornerWidth = 10;
	cornerHeight = 10;
	edgeWidth = 2;
	edgeHeight = 2;
	margins = vec4_origin;
}


void hhSuperWindow::Draw( int time, float x, float y ) {
	idWindow::Draw( time, x, y );
}

hhSuperWindow::hhSuperWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : idWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhSuperWindow::~hhSuperWindow() {
}

hhSuperWindow::hhSuperWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

bool hhSuperWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "cornerSize" ) == 0 ) {
		cornerWidth = src->ParseInt();
		src->ExpectTokenString( "," );
		cornerHeight = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "edgeSize" ) == 0 ) {
		edgeWidth = src->ParseInt();
		src->ExpectTokenString( "," );
		edgeHeight = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "margins" ) == 0 ) {
		ParseVec4( src, margins );
		return true;
	}
	if ( idStr::Icmp( _name, "cornerMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		cornerMat = declManager->FindMaterial( str );
		cornerMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "leftMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		leftMat = declManager->FindMaterial( str );
		leftMat->SetSort( SS_GUI );
		return true;
	}
	if ( idStr::Icmp( _name, "topMat" ) == 0 ) {
		idStr str;
		ParseString( src, str );
		topMat = declManager->FindMaterial( str );
		topMat->SetSort( SS_GUI );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}
void hhSuperWindow::DrawBackground( const idRectangle &drawRect ) {
	idRectangle r = drawRect;
	r.x += margins[0];
	r.y += margins[2];
	r.w -= margins[0] + margins[1];
	r.h -= margins[2] + margins[3];
	idWindow::DrawBackground( r );

	float hs, vs;
	int cw = idMath::Abs( cornerWidth );
	int ch = idMath::Abs( cornerHeight );
	int ew = idMath::Abs( edgeWidth );

	if ( cornerMat ) {
		if ( drawRect.h > idMath::Abs( cornerHeight ) ) {
			dc->DrawMaterial( drawRect.x, drawRect.y, cornerWidth, cornerHeight, cornerMat, colorWhite );
			dc->DrawMaterial( drawRect.x + drawRect.w - cw, drawRect.y, -cornerWidth, cornerHeight, cornerMat, colorWhite );
		}
		dc->DrawMaterial( drawRect.x, drawRect.y + drawRect.h - ch, cornerWidth, -cornerHeight, cornerMat, colorWhite );
		dc->DrawMaterial( drawRect.x + drawRect.w - cw, drawRect.y + drawRect.h - ch, -cornerWidth, -cornerHeight, cornerMat, colorWhite );
	}

	if ( leftMat ) {
		vs = drawRect.h / cornerMat->GetImageHeight();
		if ( drawRect.h > ch ) {
			dc->DrawMaterial( drawRect.x, drawRect.y + ch, edgeWidth, drawRect.h - ch * 2, leftMat, colorWhite, 1.0f, vs );
			dc->DrawMaterial( drawRect.x + drawRect.w - ew, drawRect.y + ch, -edgeWidth, drawRect.h - ch * 2, leftMat, colorWhite, 1.0f, vs );
		}
	}

	if ( topMat ) {
		hs = drawRect.w / cornerMat->GetImageWidth();
		if ( drawRect.h > ch ) {
			dc->DrawMaterial( drawRect.x + cw, drawRect.y, drawRect.w - cw * 2, edgeHeight, topMat, colorWhite, hs, 1.0f );
		}
		dc->DrawMaterial( drawRect.x + cw, drawRect.y + drawRect.h - edgeHeight, drawRect.w - cw * 2, -edgeHeight, topMat, colorWhite, hs, 1.0f );
	}
}

