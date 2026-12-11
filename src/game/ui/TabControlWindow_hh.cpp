// HUMANHEAD: hhTabControlWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "ButtonWindow_hh.h"
#include "TabButtonWindow_hh.h"
#include "TabControlWindow_hh.h"
#include "TabWindow_hh.h"

void hhTabControlWindow::SetDefaults( void ) {
	idWindow::SetDefaults();
}

idWinVar *hhTabControlWindow::GetWinVarByName( const char *_name, bool fixup, drawWin_t** owner ) {
	idWinVar *retVar = NULL;
	if ( idStr::Icmp( _name, "activeTab" ) == 0 ) {
		retVar = &activeTab;
	}
	if ( retVar ) {
		return retVar;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

float hhTabControlWindow::GetTabWidth( void ) {
	return tabWidth;
}

bool hhTabControlWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "tabMargins" ) == 0 ) {
		tabMargins[0] = src->ParseFloat();
		src->ExpectTokenString( "," );
		tabMargins[1] = src->ParseFloat();
		return true;
	}
	if ( idStr::Icmp( _name, "horizontal" ) == 0 ) {
		horizontal = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "tabHeight" ) == 0 ) {
		tabHeight = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "activetab" ) == 0 ) {
		activeTab = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "sepcolor" ) == 0 ) {
		ParseVec4( src, sepColor );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

void hhTabControlWindow::CalculateTabWidth( const idRectangle &drawRect ) {
	int num = tabs.Num();
	float size = horizontal ? drawRect.h : drawRect.w;
	size -= tabMargins[0] + tabMargins[1];
	if ( num ) {
		tabWidth = size / num;
	}
}

int hhTabControlWindow::GetButtonIndex( idWindow *button ) {
	int index = -1;
	for ( int i = 0; i < buttons.Num(); i++ ) {
		if ( buttons[i] == button ) {
			index = i;
		}
	}
	return index;
}

int hhTabControlWindow::GetTabIndex( idWindow *tab ) {
	int index = -1;
	for ( int i = 0; i < tabs.Num(); i++ ) {
		if ( tabs[i] == tab ) {
			index = i;
		}
	}
	return index;
}

idRectangle hhTabControlWindow::GetButtonRect( idWindow *button ) {
	int index = GetButtonIndex( button );
	idRectangle r;
	if ( horizontal ) {
		r.x = 1.0f;
		r.y = index * tabWidth + tabMargins[0];
		r.w = tabHeight;
		r.h = tabWidth;
	} else {
		r.x = index * tabWidth + tabMargins[0];
		r.y = 1.0f;
		r.w = tabWidth;
		r.h = tabHeight;
	}
	return r;
}

void hhTabControlWindow::ActivateTab( int tab ) {
	activeTab = idMath::ClampInt( 0, tabs.Num() - 1, tab );
	for ( int i = 0; i < tabs.Num(); i++ ) {
		bool isActive = ( i == activeTab );
		static_cast<hhTabWindow *>( tabs[i] )->SetActive( isActive );
		static_cast<hhTabButtonWindow *>( buttons[i] )->SetActive( isActive );
	}
}

void hhTabControlWindow::RegisterTab( idWindow *tab ) {
	tabs.Append( tab );

	hhTabButtonWindow *button = new hhTabButtonWindow( dc, gui );
	AddChild( button );
	button->SetParent( this );
	drawWin_t dw;
	dw.win = button;
	dw.simp = NULL;
	drawWindows.Append( dw );
	buttons.Append( button );

	idDict dict;
	static_cast<hhTabWindow *>( tab )->FillDictionaryWithButtonProperties( dict );
	button->UpdateFromDictionary( dict );
}

// DECOMP-TODO: the original defines CommonInit first (its static init is
// __GLOBAL__I_..CommonInit), but placing it first here shifts peephole state
// in ActivateTab/PostParse. Emission order not yet reproduced.
void hhTabControlWindow::CommonInit() {
	tabMargins.Zero();
	tabWidth = 10.0f;
	tabHeight = 20;
	activeTab = 0;
	tabs.Clear();
	buttons.Clear();
	sepColor = colorWhite;
	horizontal = false;
}

hhTabControlWindow::~hhTabControlWindow() {
	tabs.Clear();
	buttons.Clear();
}

void hhTabControlWindow::PostParse( void ) {
	ActivateTab( activeTab );
}

void hhTabControlWindow::HandleBuddyUpdate( idWindow *buddy ) {
	ActivateTab( GetButtonIndex( buddy ) );
}

void hhTabControlWindow::DrawBackground( const idRectangle &drawRect ) {
	idWindow::DrawBackground( drawRect );
	CalculateTabWidth( drawRect );
	ActivateTab( activeTab );
}

hhTabControlWindow::hhTabControlWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : idWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhTabControlWindow::hhTabControlWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}
