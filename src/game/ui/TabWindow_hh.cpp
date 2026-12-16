// HUMANHEAD: hhTabWindow, written from the Mac binary (file name UNVERIFIED).

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "TabControlWindow_hh.h"
#include "TabWindow_hh.h"

void hhTabWindow::CommonInit() {
}

bool hhTabWindow::ParseInternalVar( const char *_name, idParser *src ) {
	if ( idStr::Icmp( _name, "buttonEdgeWidth" ) == 0 ) {
		edgeWidth = src->ParseInt();
		return true;
	}
	if ( idStr::Icmp( _name, "buttonLeftMat" ) == 0 ) {
		ParseString( src, leftMat );
		return true;
	}
	if ( idStr::Icmp( _name, "buttonMiddleMat" ) == 0 ) {
		ParseString( src, middleMat );
		return true;
	}
	if ( idStr::Icmp( _name, "buttonRightMat" ) == 0 ) {
		ParseString( src, rightMat );
		return true;
	}
	if ( idStr::Icmp( _name, "buttonActiveLeftMat" ) == 0 ) {
		ParseString( src, activeLeftMat );
		return true;
	}
	if ( idStr::Icmp( _name, "buttonActiveMiddleMat" ) == 0 ) {
		ParseString( src, activeMiddleMat );
		return true;
	}
	if ( idStr::Icmp( _name, "buttonActiveRightMat" ) == 0 ) {
		ParseString( src, activeRightMat );
		return true;
	}
	if ( idStr::Icmp( _name, "activeColor" ) == 0 ) {
		ParseVec4( src, activeColor );
		return true;
	}
	if ( idStr::Icmp( _name, "hoverMatColor" ) == 0 ) {
		ParseVec4( src, hoverMatColor );
		return true;
	}
	if ( idStr::Icmp( _name, "seperatorLines" ) == 0 ) {
		ParseVec4( src, seperatorLines );
		return true;
	}
	if ( idStr::Icmp( _name, "seperatorMargin" ) == 0 ) {
		seperatorMargin = src->ParseBool();
		return true;
	}
	return idWindow::ParseInternalVar( _name, src );
}

hhTabControlWindow *hhTabWindow::GetController( void ) {
	if ( !parent ) {
		return NULL;
	}
	return dynamic_cast<hhTabControlWindow *>( parent );
}

hhTabWindow::hhTabWindow( idDeviceContext *d, idUserInterfaceLocal *g ) : idWindow( d, g ) {
	dc = d;
	gui = g;
	CommonInit();
}

hhTabWindow::hhTabWindow( idUserInterfaceLocal *g ) : idWindow( g ) {
	gui = g;
	CommonInit();
}

hhTabWindow::~hhTabWindow() {
}

void hhTabWindow::SetActive( bool b ) {
	if ( visible != b ) {
		visible = b;
		if ( b && IsParsed() && IsReallyVisible() ) {
			RunScript( ON_TABACTIVATE );
			if ( cmd.Length() ) {
				if ( gui->GetPendingCmd().Length() ) {
					gui->GetPendingCmd() += " ; ";
				}
				gui->GetPendingCmd() += cmd;
			}
		}
	}
}

void hhTabWindow::DrawBackground( const idRectangle &drawRect ) {
	idWindow::DrawBackground( drawRect );

	hhTabControlWindow *controller = GetController();
	if ( !controller ) {
		return;
	}

	idVec4 color;
	color = idVec4( controller->sepColor.x, controller->sepColor.y, controller->sepColor.z, controller->sepColor.w );
	idVec2 margins = controller->tabMargins;
	idRectangle r = drawRect;

	if ( !seperatorMargin ) {
		if ( controller->horizontal ) {
			r.y += margins[0];
			r.h -= margins[0] + margins[1];
		} else {
			r.x += margins[0];
			r.w -= margins[0] + margins[1];
		}
	}

	if ( seperatorLines[0] != 0.0f ) {
		dc->DrawFilledRect( r.x, r.y, 1.0f, r.h, color );
	}
	if ( seperatorLines[1] != 0.0f ) {
		dc->DrawFilledRect( r.x + r.w - 1.0f, r.y, 1.0f, r.h, color );
	}
	if ( seperatorLines[2] != 0.0f ) {
		dc->DrawFilledRect( r.x, r.y, r.w, 1.0f, color );
	}
	if ( seperatorLines[3] != 0.0f ) {
		dc->DrawFilledRect( r.x, r.y + r.h - 1.0f, r.w, 1.0f, color );
	}
}

void hhTabWindow::FillDictionaryWithButtonProperties( idDict &dict ) {
	dict.Set( "text", va( "\"%s\"", text.c_str() ) );
	dict.Set( "textalign", va( "%d", textAlign ) );
	dict.Set( "textalignx", va( "%.2f", textAlignx ) );
	dict.Set( "textaligny", va( "%.2f", textAligny ) );
	dict.Set( "textscale", va( "%.2f", (float)textScale ) );
	dict.Set( "shadow", va( "%d", textShadow ) );
	dict.Set( "matcolor", va( "%.2f, %.2f, %.2f, %.2f", matColor.x(), matColor.y(), matColor.z(), matColor.w() ) );
	dict.Set( "forecolor", va( "%.2f, %.2f, %.2f, %.2f", foreColor.x(), foreColor.y(), foreColor.z(), foreColor.w() ) );
	dict.Set( "hovercolor", va( "%.2f, %.2f, %.2f, %.2f", hoverColor.x(), hoverColor.y(), hoverColor.z(), hoverColor.w() ) );
	dict.Set( "hovermatcolor", va( "%.2f, %.2f, %.2f, %.2f", hoverMatColor.x, hoverMatColor.y, hoverMatColor.z, hoverMatColor.w ) );
	dict.Set( "activeColor", va( "%.2f, %.2f, %.2f, %.2f", activeColor.x, activeColor.y, activeColor.z, activeColor.w ) );
	dict.Set( "shear", va( "%.2f, %.2f", shear.x(), shear.y() ) );
	dict.Set( "leftMat", leftMat );
	dict.Set( "middleMat", middleMat );
	dict.Set( "activeLeftMat", activeLeftMat );
	dict.Set( "activeMiddleMat", activeMiddleMat );
	dict.Set( "edgeWidth", va( "%d", edgeWidth ) );
	if ( rightMat.Length() ) {
		dict.Set( "rightMat", rightMat );
	}
	if ( activeRightMat.Length() ) {
		dict.Set( "activeRightMat", activeRightMat );
	}
	hhTabControlWindow *controller = GetController();
	if ( controller ) {
		dict.Set( "horizontal", va( "%d", controller->horizontal ) );
	}

	// the button draws these now
	text = "";
	shear.Zero();
}

void hhTabWindow::SetDefaults( void ) {
	idWindow::SetDefaults();
	seperatorMargin = false;
	seperatorLines = idVec4( 0.0f, 0.0f, 0.0f, 0.0f );
	hoverMatColor = colorWhite;
	activeColor = colorWhite;
	edgeWidth = 8;
	leftMat = "guis/assets/menu/tabedge.tga";
	middleMat = "guis/assets/menu/tabstrip.tga";
	rightMat = "";
	activeLeftMat = "guis/assets/menu/tabedgeactive.tga";
	activeMiddleMat = "guis/assets/menu/tabstripactive.tga";
	activeRightMat = "";
	textAlign = 1;
	textAligny = -3.0f;
	textScale = 0.33f;
	backColor = idVec4( 0.2f, 0.2f, 0.2f, 1.0f );
	matColor = idVec4( 1.0f, 1.0f, 1.0f, 1.0f );
	foreColor = idVec4( 1.0f, 1.0f, 1.0f, 1.0f );
	hoverColor = idVec4( 1.0f, 1.0f, 0.0f, 1.0f );
	textShadow = 1;
	text = idStr( "Not set" );
}
