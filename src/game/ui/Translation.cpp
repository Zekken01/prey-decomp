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

static idCVar gui_translationOffset_x( "gui_translationOffset_x", "10", CVAR_GUI | CVAR_FLOAT, "amount to displace gui translations" );
static idCVar gui_translationOffset_y( "gui_translationOffset_y", "3", CVAR_GUI | CVAR_FLOAT, "amount to displace gui translations" );
static idCVar gui_translationOffset_z( "gui_translationOffset_z", "5", CVAR_GUI | CVAR_FLOAT, "amount to displace gui translations" );
static idCVar gui_translationOffset_vertical( "gui_translationOffset_vertical", "-40", CVAR_GUI | CVAR_FLOAT, "amount to displace gui translations" );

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

// HUMANHEAD: the Hermite points and slopes are named constants in the binary
const float translationN1 = 2.0f;
const float translationN2 = 1.0f;
const float translationS1 = 1.0f;
const float translationS2 = -2.0f;

/*
===============
idWindow::DrawAlienTranslation
===============
*/
void idWindow::DrawAlienTranslation( float alpha, bool translated ) {
	if ( alpha == 0.0f ) {
		return;
	}
	if ( fontNum != dc->FindFont( "fonts/alien" ) || ( flags & WIN_NOTRANSLATE ) ) {
		return;
	}

	idRectangle rect = textRect;
	int normalFont = dc->FindFont( "fonts" );
	idVec4 color = foreColor;
	float time = gui->GetTime() * 0.0625f;

	if ( translated ) {
		idVec3 offset;
		offset.x = idMath::Cos( time * 0.01f ) * gui_translationOffset_x.GetFloat() * alpha;
		offset.y = ( idMath::Sin( time * 0.02f ) * gui_translationOffset_y.GetFloat() + gui_translationOffset_vertical.GetFloat() ) * alpha;
		offset.z = alpha * gui_translationOffset_z.GetFloat();
		dc->alienPasses = 10;
		dc->alienSpread = 0.0f;
		dc->alienJitter = 0.04f;
		dc->alienOffset = offset * Hermite( alpha, translationN1, translationN2, translationS1, translationS2 );
		color.w = 0.05f;
		dc->DrawText( text, textScale, textAlign, color, rect, !( flags & WIN_NOWRAP ), -1 );

		dc->SetFont( normalFont );
		rect.y -= 6.0f;
		dc->alienPasses = 15;
		dc->alienSpread = 0.4f;
		dc->DrawText( text, textScale, textAlign, color, rect, !( flags & WIN_NOWRAP ), -1 );

		dc->alienPasses = 1;
		dc->alienSpread = 1.0f;
		dc->alienJitter = 0.0f;
		color.x *= 1.5f;
		color.y *= 1.5f;
		color.z *= 1.5f;
		color.w = ( idMath::Sin( time * 0.02f ) * 0.4f + 1.0f ) * alpha;
	} else {
		dc->SetFont( normalFont );
		rect.y -= 6.0f;
		color.w = alpha;
	}
	dc->DrawText( text, textScale, textAlign, color, rect, !( flags & WIN_NOWRAP ), -1 );
	dc->alienPasses = 0;
	dc->SetFont( fontNum );
	dc->alienOffset.Zero();
}

/*
===============
idSimpleWindow::DrawAlienTranslation
===============
*/
void idSimpleWindow::DrawAlienTranslation( float alpha, bool translated ) {
	if ( alpha == 0.0f ) {
		return;
	}
	if ( fontNum != dc->FindFont( "fonts/alien" ) || ( flags & WIN_NOTRANSLATE ) ) {
		return;
	}

	idRectangle rect = textRect;
	int normalFont = dc->FindFont( "fonts" );
	idVec4 color = foreColor;
	float time = gui->GetTime() * 0.0625f;

	if ( translated ) {
		idVec3 offset;
		offset.x = idMath::Cos( time * 0.01f ) * gui_translationOffset_x.GetFloat() * alpha;
		offset.y = ( idMath::Sin( time * 0.02f ) * gui_translationOffset_y.GetFloat() + gui_translationOffset_vertical.GetFloat() ) * alpha;
		offset.z = alpha * gui_translationOffset_z.GetFloat();
		dc->alienPasses = 10;
		dc->alienSpread = 0.0f;
		dc->alienJitter = 0.04f;
		dc->alienOffset = offset * Hermite( alpha, translationN1, translationN2, translationS1, translationS2 );
		color.w = 0.05f;
		dc->DrawText( text, textScale, textAlign, color, rect, !( flags & WIN_NOWRAP ), -1 );

		dc->SetFont( normalFont );
		rect.y -= 6.0f;
		dc->alienPasses = 15;
		dc->alienSpread = 0.4f;
		dc->DrawText( text, textScale, textAlign, color, rect, !( flags & WIN_NOWRAP ), -1 );

		dc->alienPasses = 1;
		dc->alienSpread = 1.0f;
		dc->alienJitter = 0.0f;
		color.x *= 1.5f;
		color.y *= 1.5f;
		color.z *= 1.5f;
		color.w = ( idMath::Sin( time * 0.02f ) * 0.4f + 1.0f ) * alpha;
	} else {
		dc->SetFont( normalFont );
		rect.y -= 6.0f;
		color.w = alpha;
	}
	dc->DrawText( text, textScale, textAlign, color, rect, !( flags & WIN_NOWRAP ), -1 );
	dc->alienPasses = 0;
	dc->SetFont( fontNum );
	dc->alienOffset.Zero();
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
	if ( visible && parentVisible ) {
		return true;
	}
	return false;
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

/*
===============
idWindow::ClearDuplicateTransitions
===============
*/
void idWindow::ClearDuplicateTransitions( idWinVar *var ) {
	int i;
	int c = transitions.Num();
	for ( i = 0; i < c; i++ ) {
		if ( transitions[i].data == var ) {
			transitions.RemoveIndex( i );
			i--;
			c--;
		}
	}
	for ( i = 0; i < children.Num(); i++ ) {
		children[i]->ClearDuplicateTransitions( var );
	}
}

/*
===============
idWindow::RecurseForWindowWithBinding
===============
*/
idWindow *idWindow::RecurseForWindowWithBinding( const char *bind ) {
	idWinVar *wv = GetWinVarByName( "bind" );
	if ( wv ) {
		if ( !idStr::Icmp( bind, wv->GetName() ) ) {
			return this;
		}
	}
	for ( int i = 0; i < children.Num(); i++ ) {
		idWindow *win = children[i]->RecurseForWindowWithBinding( bind );
		if ( win ) {
			return win;
		}
	}
	return NULL;
}

/*
===============
idWindow::TranslateText
===============
*/
void idWindow::TranslateText( idStr &text ) {
	if ( text.Length() <= 0 ) {
		return;
	}
	float alpha = gui->State().GetFloat( "translationAlpha" );
	MangleText( text, alpha );
}

/*
===============
idSimpleWindow::TranslateText
===============
*/
void idSimpleWindow::TranslateText( idStr &text ) {
	if ( text.Length() <= 0 ) {
		return;
	}
	float alpha = gui->State().GetFloat( "translationAlpha" );
	MangleText( text, alpha );
}
