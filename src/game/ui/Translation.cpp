// HUMANHEAD: alien text translation and window helpers that Prey keeps in one
// translation unit. Written from the Mac binary; file name UNVERIFIED.

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "SimpleWindow.h"
#include "UserInterfaceLocal.h"

/*
===============
idUserInterface::Translate
===============
*/
void idUserInterface::Translate( const char *fontname ) {
}

/*
===============
idUserInterfaceLocal::Translate
===============
*/
void idUserInterfaceLocal::Translate( const char *fontname ) {
	if ( desktop ) {
		desktop->SetFontForAllChildren( fontname );
	}
}

/*
===============
SawTooth
===============
*/
float SawTooth( float t ) {
	if ( t < 0.5f ) {
		return t * 2.0f;
	}
	return ( 1.0f - t ) * 2.0f;
}

/*
===============
Hermite
===============
*/
float Hermite( float t, float p0, float p1, float m0, float m1 ) {
	float t2 = t * t;
	float t3 = t * t2;
	return ( 2.0f * t3 - 3.0f * t2 + 1.0f ) * p0 + ( -2.0f * t3 + 3.0f * t2 ) * p1 + ( t3 - 2.0f * t2 + t ) * m0 + ( t3 - t2 ) * m1;
}

/*
===============
ValidCharacter
===============
*/
bool ValidCharacter( char c ) {
	return ( c != '\\' && ( c == '\t' || c == '\n' || c >= 32 ) );
}

// character ranges that alien text shifts within
int MangleGroups[5][2] = {
	{ '0', '9' },
	{ 'A', 'Z' },
	{ 'a', 'z' },
	{ 128, 167 },
	{ 224, 240 }
};

/*
===============
MangleGroup
===============
*/
int MangleGroup( char c ) {
	for ( int i = 0; i < 5; i++ ) {
		if ( c >= MangleGroups[i][0] && c <= MangleGroups[i][1] ) {
			return i;
		}
	}
	return -1;
}

/*
===============
idWindow::ResetCapture
===============
*/
void idWindow::ResetCapture( void ) {
	captureChild = NULL;
	overChild = NULL;
}

/*
===============
idSimpleWindow::SetFontForAllChildren
===============
*/
void idSimpleWindow::SetFontForAllChildren( const char *fontName ) {
	fontNum = dc->FindFont( fontName );
	dc->SetFont( fontNum );
}

/*
===============
idWindow::IsParsed
===============
*/
bool idWindow::IsParsed( void ) {
	return gui && gui->GetDesktop() && ( gui->GetDesktop()->flags & WIN_PARSED );
}

/*
===============
ManglableCharacter
===============
*/
bool ManglableCharacter( char c ) {
	return MangleGroup( c ) != -1;
}

/*
===============
ShiftCharacter
===============
*/
char ShiftCharacter( char c, int delta ) {
	int group = MangleGroup( c );
	int low = MangleGroups[group][0];
	int range = MangleGroups[group][1] - low + 1;
	return low + ( abs( delta / range ) * range + range + ( delta + ( c - low ) ) ) % range;
}

/*
===============
DeltaValue
===============
*/
int DeltaValue( int i, float t ) {
	return (int)( SawTooth( t ) * ( idMath::Sin( i + 1 ) * 50.0f ) );
}

/*
===============
idWindow::IsReallyVisible
===============
*/
bool idWindow::IsReallyVisible( void ) {
	bool parentVisible = true;
	if ( parent ) {
		parentVisible = parent->IsReallyVisible();
	}
	return visible && parentVisible;
}

/*
===============
idWindow::SetFontForAllChildren
===============
*/
void idWindow::SetFontForAllChildren( const char *fontName ) {
	fontNum = dc->FindFont( fontName );
	SetFont();
	int c = drawWindows.Num();
	for ( int i = 0; i < c; i++ ) {
		if ( drawWindows[i].win ) {
			drawWindows[i].win->SetFontForAllChildren( fontName );
		} else {
			drawWindows[i].simp->SetFontForAllChildren( fontName );
		}
	}
}

/*
===============
MangleText
===============
*/
void MangleText( idStr &text, float t ) {
	int len = text.Length();
	for ( int i = 0; i < len; i++ ) {
		if ( !ValidCharacter( text[i] ) ) {
			common->Error( "Bad character in translatable string: 0x%x\n", text[i] );
			return;
		}
		if ( ManglableCharacter( text[i] ) ) {
			text[i] = ShiftCharacter( text[i], DeltaValue( i, t ) );
		}
	}
}
