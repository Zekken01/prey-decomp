// HUMANHEAD: hhSplineWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "SplineWindow_hh.h"

void hhSplineWindow::CommonInit() {
	active = false;
	done = false;
	onStart = false;
	onCallReset = false;
	onCallEnable = false;
	onCallDisable = false;
	splineIn = true;
	startTime = 0.0f;
	duration = 1000.0f;
	trailOffset = 0.01f;
	trails = 10;
	splinePoints = 5;
}

hhSplineWindow::hhSplineWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : idWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhSplineWindow::hhSplineWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

void hhSplineWindow::SetDefaults( void ) {
	idWindow::SetDefaults();
	SetFlag( WIN_NOCLIP );
}

hhSplineWindow::~hhSplineWindow() {
}

void hhSplineWindow::StopSpline( void ) {
	active = false;
	done = true;
}

void hhSplineWindow::StartSplineIn( void ) {
	if ( splineIn == true ) {
		active = true;
		done = false;
		startTime = gui->GetTime();
	}
}


void hhSplineWindow::WriteToSaveGame( idFile *savefile ) {
	idWindow::WriteToSaveGame( savefile );
	onStart.WriteToSaveGame( savefile );
	onCallReset.WriteToSaveGame( savefile );
	onCallEnable.WriteToSaveGame( savefile );
	onCallDisable.WriteToSaveGame( savefile );
	splineIn.WriteToSaveGame( savefile );
	savefile->Write( &startTime, sizeof( startTime ) );
	savefile->Write( &duration, sizeof( duration ) );
	savefile->Write( &trailOffset, sizeof( trailOffset ) );
	savefile->Write( &trails, sizeof( trails ) );
	savefile->Write( &splinePoints, sizeof( splinePoints ) );
	savefile->Write( &active, sizeof( active ) );
	savefile->Write( &done, sizeof( done ) );
}

void hhSplineWindow::ReadFromSaveGame( idFile *savefile ) {
	idWindow::ReadFromSaveGame( savefile );
	onStart.ReadFromSaveGame( savefile );
	onCallReset.ReadFromSaveGame( savefile );
	onCallEnable.ReadFromSaveGame( savefile );
	onCallDisable.ReadFromSaveGame( savefile );
	splineIn.ReadFromSaveGame( savefile );
	savefile->Read( &startTime, sizeof( startTime ) );
	savefile->Read( &duration, sizeof( duration ) );
	savefile->Read( &trailOffset, sizeof( trailOffset ) );
	savefile->Read( &trails, sizeof( trails ) );
	savefile->Read( &splinePoints, sizeof( splinePoints ) );
	savefile->Read( &active, sizeof( active ) );
	savefile->Read( &done, sizeof( done ) );
}

idWinVar *hhSplineWindow::GetWinVarByName( const char *_name, bool fixup, drawWin_t** owner ) {
	idWinVar *retVar = NULL;
	if ( idStr::Icmp( _name, "onStart" ) == 0 ) {
		retVar = &onStart;
	}
	if ( idStr::Icmp( _name, "onCallReset" ) == 0 ) {
		retVar = &onCallReset;
	}
	if ( idStr::Icmp( _name, "onCallEnable" ) == 0 ) {
		retVar = &onCallEnable;
	}
	if ( idStr::Icmp( _name, "onCallDisable" ) == 0 ) {
		retVar = &onCallDisable;
	}
	if ( idStr::Icmp( _name, "splineIn" ) == 0 ) {
		retVar = &splineIn;
	}
	if ( retVar ) {
		return retVar;
	}
	return idWindow::GetWinVarByName( _name, fixup, owner );
}

void hhSplineWindow::ResetSpline( void ) {
	active = false;
	done = false;
	startTime = 0.0f;
}

void hhSplineWindow::Redraw( float x, float y ) {
	UpdateCalls();
	idWindow::Redraw( x, y );
}

bool hhSplineWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "onStart" ) == 0 ) {
		onStart = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "onCallReset" ) == 0 ) {
		onCallReset = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "onCallEnable" ) == 0 ) {
		onCallEnable = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "onCallDisable" ) == 0 ) {
		onCallDisable = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "splineIn" ) == 0 ) {
		splineIn = src->ParseBool();
		return true;
	}
	if ( idStr::Icmp( _name, "duration" ) == 0 ) {
		duration = src->ParseFloat();
		return true;
	}
	if ( idStr::Icmp( _name, "trailOffset" ) == 0 ) {
		trailOffset = src->ParseFloat();
		return true;
	}
	if ( idStr::Icmp( _name, "splinePoints" ) == 0 ) {
		splinePoints = src->ParseInt();
		splinePoints = idMath::ClampInt( 3, 100, splinePoints );
		return true;
	}
	if ( idStr::Icmp( _name, "trails" ) == 0 ) {
		trails = src->ParseInt();
		trails = idMath::ClampInt( 1, 1000, trails );
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

void hhSplineWindow::UpdateCalls( void ) {
	if ( onCallReset == true ) {
		onCallReset = false;
		gui->GetDesktop()->RunNamedEvent( "Reset" );
	}
	if ( onCallEnable == true ) {
		onCallEnable = false;
		gui->GetDesktop()->RunNamedEvent( "Enable" );
	}
	if ( onCallDisable == true ) {
		onCallDisable = false;
		gui->GetDesktop()->RunNamedEvent( "Disable" );
	}
	if ( onStart == true ) {
		onStart = false;
		StartSplineIn();
	}
}

void hhSplineWindow::Draw( int time, float x, float y ) {
	// HUMANHEAD: unused; the original compiles this function later than those without inline calls
	idDrawVert unused;

	if ( !text.Length() ) {
		return;
	}

	float t = gui->GetTime() - startTime;
	idVec4 color = foreColor;

	if ( active && t > duration + duration * trailOffset * trails ) {
		StopSpline();
	}

	if ( active && duration != 0.0f ) {
		float frac = t / duration;
		frac = idMath::ClampFloat( 0.0f, 1.0f, frac );
		int count = trails;
		frac = 1.0f - frac;
		float offset = trailOffset;
		if ( t > duration ) {
			double over = t - duration;
			float fade = over / ( duration * trailOffset * trails );
			count -= over / ( trailOffset * duration );
			count = idMath::ClampInt( 1, 1000, count );
			offset *= 1.0f - fade;
		}
		float range = 1.0f - frac;
		float step = range / trails;
		dc->splinePoints = splinePoints;
		for ( int i = count - 1; i >= 0; i-- ) {
			color.w = idMath::ClampFloat( 0.0f, 1.0f, range - step * i );
			dc->splineOffset = i * offset + frac;
			dc->DrawText( text.c_str(), textScale, textAlign, color, textRect, !( flags & WIN_NOWRAP ) );
			dc->splineOffset = 0.0f;
		}
	} else {
		dc->DrawText( text.c_str(), textScale, textAlign, color, textRect, !( flags & WIN_NOWRAP ) );
	}
}
