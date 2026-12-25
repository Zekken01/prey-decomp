// HUMANHEAD: hhCreditWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "CreditWindow_hh.h"

void hhCreditWindow::CommonInit() {
	enabled = false;
}

hhCreditWindow::hhCreditWindow( idUserInterfaceLocal *g ) : hhSplineWindow( g ) {
	gui = g;
	CommonInit();
}

void hhCreditWindow::SetDefaults( void ) {
	hhSplineWindow::SetDefaults();
}

hhCreditWindow::hhCreditWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : hhSplineWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhCreditWindow::~hhCreditWindow() {
}

void hhCreditWindow::WriteToSaveGame( idFile *savefile ) {
	hhSplineWindow::WriteToSaveGame( savefile );
	savefile->Write( &enabled, sizeof( enabled ) );
}

void hhCreditWindow::ReadFromSaveGame( idFile *savefile ) {
	hhSplineWindow::ReadFromSaveGame( savefile );
	savefile->Read( &enabled, sizeof( enabled ) );
}

void hhCreditWindow::RunNamedEvent( const char *eventName ) {
	idWindow::RunNamedEvent( eventName );
	if ( idStr::Icmp( eventName, "Reset" ) == 0 ) {
		ResetSpline();
	}
	if ( idStr::Icmp( eventName, "Enable" ) == 0 ) {
		enabled = true;
	}
	if ( idStr::Icmp( eventName, "Disable" ) == 0 ) {
		enabled = false;
	}
}

void hhCreditWindow::ResetSpline( void ) {
	hhSplineWindow::ResetSpline();
}

void hhCreditWindow::Redraw( float x, float y ) {
	hhSplineWindow::Redraw( x, y );
	if ( enabled && noTime == true && actualY < 350.0f ) {
		ResetTime( 0 );
	}
}


