/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company. 

This file is part of the Doom 3 GPL Source Code (?Doom 3 Source Code?).  

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "UserInterfaceLocal.h"
#include "SimpleWindow.h"
#include "DemoState.h"


idSimpleWindow::idSimpleWindow(idWindow *win) {
// HUMANHEAD
	demoState = NULL;
// HUMANHEAD END
	gui = win->GetGui();
	dc = win->dc;
	drawRect = win->drawRect;
	clientRect = win->clientRect;
	textRect = win->textRect;
	origin = win->origin;
	fontNum = win->fontNum;
	name = win->name;
	matScalex = win->matScalex;
	matScaley = win->matScaley;
	borderSize = win->borderSize;
	textAlign = win->textAlign;
	textAlignx = win->textAlignx;
	textAligny = win->textAligny;
	background = win->background;
	flags = win->flags;
	textShadow = win->textShadow;

	visible = win->visible;
	text = win->text;
	rect = win->rect;
	backColor = win->backColor;
	matColor = win->matColor;
	foreColor = win->foreColor;
	borderColor = win->borderColor;
	textScale = win->textScale;
	rotate = win->rotate;
	shear = win->shear;
	backGroundName = win->backGroundName;
	if (backGroundName.Length()) {
		background = declManager->FindMaterial(backGroundName);
		background->SetSort( SS_GUI );
		background->SetImageClassifications( 1 );	// just for resource tracking
	}
	backGroundName.SetMaterialPtr(&background);

// 
//  added parent
	mParent = win->GetParent();
// 

	hideCursor = win->hideCursor;

	idWindow *parent = win->GetParent();
	if (parent) {
		if (text.NeedsUpdate()) {
			parent->AddUpdateVar(&text);
		}
		if (visible.NeedsUpdate()) {
			parent->AddUpdateVar(&visible);
		}
		if (rect.NeedsUpdate()) {
			parent->AddUpdateVar(&rect);
		}
		if (backColor.NeedsUpdate()) {
			parent->AddUpdateVar(&backColor);
		}
		if (matColor.NeedsUpdate()) {
			parent->AddUpdateVar(&matColor);
		}
		if (foreColor.NeedsUpdate()) {
			parent->AddUpdateVar(&foreColor);
		}
		if (borderColor.NeedsUpdate()) {
			parent->AddUpdateVar(&borderColor);
		}
		if (textScale.NeedsUpdate()) {
			parent->AddUpdateVar(&textScale);
		}
		if (rotate.NeedsUpdate()) {
			parent->AddUpdateVar(&rotate);
		}
		if (shear.NeedsUpdate()) {
			parent->AddUpdateVar(&shear);
		}
		if (backGroundName.NeedsUpdate()) {
			parent->AddUpdateVar(&backGroundName);
		}
	}
}

idSimpleWindow::~idSimpleWindow() {
	// HUMANHEAD
	if ( demoState ) {
		delete demoState;
		demoState = NULL;
	}
	// HUMANHEAD END
}

void idSimpleWindow::StateChanged( bool redraw ) {
	if ( redraw && background && background->CinematicLength() ) { 
		background->UpdateCinematic( gui->GetTime() );
	}
}

void idSimpleWindow::SetupTransforms(float x, float y) {
	static idMat3 trans;
	static idVec3 org;

	trans.Identity();
	org.Set( origin.x + x, origin.y + y, 0 );
	if ( rotate ) {
		static idRotation rot;
		static idVec3 vec( 0, 0, 1 );
		rot.Set( org, vec, rotate );
		trans = rot.ToMat3();
	}

	static idMat3 smat;
	smat.Identity();
	if (shear.x() || shear.y()) {
		smat[0][1] = shear.x();
		smat[1][0] = shear.y();
		trans *= smat;
	}

	if ( !trans.IsIdentity() ) {
		dc->SetTransformInfo( org, trans );
	}
}

void idSimpleWindow::DrawBackground(const idRectangle &drawRect) {
	if (backColor.w() > 0) {
		dc->DrawFilledRect(drawRect.x, drawRect.y, drawRect.w, drawRect.h, backColor);
	}

	if (background) {
		if (matColor.w() > 0) {
			float scalex, scaley;
			if ( flags & WIN_NATURALMAT ) {
				scalex = drawRect.w / background->GetImageWidth();
				scaley = drawRect.h / background->GetImageHeight();
			} else {
				scalex = matScalex;
				scaley = matScaley;
			}
			dc->DrawMaterial(drawRect.x, drawRect.y, drawRect.w, drawRect.h, background, matColor, scalex, scaley);
		}
	}
}

void idSimpleWindow::DrawBorderAndCaption(const idRectangle &drawRect) {
	if (flags & WIN_BORDER) {
		if (borderSize) {
			dc->DrawRect(drawRect.x, drawRect.y, drawRect.w, drawRect.h, borderSize, borderColor);
		}
	}
}

void idSimpleWindow::CalcClientRect(float xofs, float yofs) {

	drawRect = rect;

	if ( flags & WIN_INVERTRECT ) {
		drawRect.x = rect.x() - rect.w();
		drawRect.y = rect.y() - rect.h();
	}
	
	drawRect.x += xofs;
	drawRect.y += yofs;

	clientRect = drawRect;
	if (rect.h() > 0.0 && rect.w() > 0.0) {

		if (flags & WIN_BORDER && borderSize != 0.0) {
			clientRect.x += borderSize;
			clientRect.y += borderSize;
			clientRect.w -= borderSize;
			clientRect.h -= borderSize;
		}

		textRect = clientRect;
		textRect.x += 2.0;
	 	textRect.w -= 2.0;
		textRect.y += 2.0;
		textRect.h -= 2.0;
		textRect.x += textAlignx;
		textRect.y += textAligny;

	}
	origin.Set( rect.x() + ( rect.w() / 2 ), rect.y() + ( rect.h() / 2 ) );

}


void idSimpleWindow::Redraw(float x, float y) {
	
	if (!visible) {
		return;
	}

	CalcClientRect(0, 0);
	dc->SetFont(fontNum);
	drawRect.Offset(x, y);
	clientRect.Offset(x, y);
	textRect.Offset(x, y);
	SetupTransforms(x, y);
	if ( flags & WIN_NOCLIP ) {
		dc->EnableClipping( false );
	}
	DrawBackground(drawRect);
	DrawBorderAndCaption(drawRect);

	// HUMANHEAD: alien text fades out as the gui's translation amount grows
	bool translated;
	float translation = gui->GetTranslation();
	idVec4 color = foreColor;
	bool alien = false;
	if ( translation > 0.0f ) {
		alien = ( fontNum == dc->FindFont( "fonts/alien" ) );
		if ( alien ) {
			translated = gui->State().GetBool( "translationProject", "1" );
			float minAlpha = translated ? 0.2f : 0.0f;
			color.w *= minAlpha + ( 1.0f - minAlpha ) * ( 1.0f - translation );
		}
	}
	// HUMANHEAD END

	if ( textShadow ) {
		idStr shadowText = text;
		idRectangle shadowRect = textRect;

		shadowText.RemoveColors();
		shadowRect.x += textShadow;
		shadowRect.y += textShadow;

		idVec4 shadowColor = colorBlack;	// HUMANHEAD: shadow takes the text alpha
		shadowColor.w = color.w;
		dc->DrawText( shadowText, textScale, textAlign, shadowColor, shadowRect, !( flags & WIN_NOWRAP ), -1 );
	}
	dc->DrawText(text.c_str(), textScale, textAlign, color, textRect, !( flags & WIN_NOWRAP ), -1);
	dc->SetTransformInfo(vec3_origin, mat3_identity);
	if ( flags & WIN_NOCLIP ) {
		dc->EnableClipping( true );
	}

	// HUMANHEAD
	if ( translation > 0.0f && alien ) {
		DrawAlienTranslation( translation, translated );
	}
	if ( idWindow::gui_debug.GetInteger() ) {
		dc->EnableClipping( false );
		dc->DrawRect( drawRect.x, drawRect.y, drawRect.w, drawRect.h, 1, idDeviceContext::colorBlue );
		dc->EnableClipping( true );
	}
	// HUMANHEAD END

	drawRect.Offset(-x, -y);
	clientRect.Offset(-x, -y);
	textRect.Offset(-x, -y);
}

int idSimpleWindow::GetWinVarOffset( idWinVar *wv, drawWin_t* owner) {
	int ret = -1;

	if ( wv == &rect ) {
		ret = (int)&( ( idSimpleWindow * ) 0 )->rect;
	}

	if ( wv == &backColor ) {
		ret = (int)&( ( idSimpleWindow * ) 0 )->backColor;
	}

	if ( wv == &matColor ) {
		ret = (int)&( ( idSimpleWindow * ) 0 )->matColor;
	}

	if ( wv == &foreColor ) {
		ret = (int)&( ( idSimpleWindow * ) 0 )->foreColor;
	}

	if ( wv == &borderColor ) {
		ret = (int)&( ( idSimpleWindow * ) 0 )->borderColor;
	}

	if ( wv == &textScale ) {
		ret = (int)&( ( idSimpleWindow * ) 0 )->textScale;
	}

	if ( wv == &rotate ) {
		ret = (int)&( ( idSimpleWindow * ) 0 )->rotate;
	}

	if ( ret != -1 ) {
		owner->simp = this;
	}
	return ret;
}

idWinVar *idSimpleWindow::GetWinVarByName(const char *_name) {
	idWinVar *retVar = NULL;
	if (idStr::Icmp(_name, "background") == 0) {
		retVar = &backGroundName;
	}
	if (idStr::Icmp(_name, "visible") == 0) {
		retVar = &visible;
	}
	if (idStr::Icmp(_name, "rect") == 0) {
		retVar = &rect;
	}
	if (idStr::Icmp(_name, "backColor") == 0) {
		retVar = &backColor;
	}
	if (idStr::Icmp(_name, "matColor") == 0) {
		retVar = &matColor;
	}
	if (idStr::Icmp(_name, "foreColor") == 0) {
		retVar = &foreColor;
	}
	if (idStr::Icmp(_name, "borderColor") == 0) {
		retVar = &borderColor;
	}
	if (idStr::Icmp(_name, "textScale") == 0) {
		retVar = &textScale;
	}
	if (idStr::Icmp(_name, "rotate") == 0) {
		retVar = &rotate;
	}
	if (idStr::Icmp(_name, "shear") == 0) {
		retVar = &shear;
	}
	if (idStr::Icmp(_name, "text") == 0) {
		retVar = &text;
	}
	return retVar;
}

/*
========================
idSimpleWindow::WriteToSaveGame
========================
*/
void idSimpleWindow::WriteToSaveGame( idFile *savefile ) {

	savefile->Write( &flags, sizeof( flags ) );
	savefile->Write( &drawRect, sizeof( drawRect ) );
	savefile->Write( &clientRect, sizeof( clientRect ) );
	savefile->Write( &textRect, sizeof( textRect ) );
	savefile->Write( &origin, sizeof( origin ) );
	savefile->Write( &fontNum, sizeof( fontNum ) );
	savefile->Write( &matScalex, sizeof( matScalex ) );
	savefile->Write( &matScaley, sizeof( matScaley ) );
	savefile->Write( &borderSize, sizeof( borderSize ) );
	savefile->Write( &textAlign, sizeof( textAlign ) );
	savefile->Write( &textAlignx, sizeof( textAlignx ) );
	savefile->Write( &textAligny, sizeof( textAligny ) );
	savefile->Write( &textShadow, sizeof( textShadow ) );

	text.WriteToSaveGame( savefile );
	visible.WriteToSaveGame( savefile );
	rect.WriteToSaveGame( savefile );
	backColor.WriteToSaveGame( savefile );
	matColor.WriteToSaveGame( savefile );
	foreColor.WriteToSaveGame( savefile );
	borderColor.WriteToSaveGame( savefile );
	textScale.WriteToSaveGame( savefile );
	rotate.WriteToSaveGame( savefile );
	shear.WriteToSaveGame( savefile );
	backGroundName.WriteToSaveGame( savefile );

	int stringLen;

	if ( background ) {
		stringLen = strlen( background->GetName() );
		savefile->Write( &stringLen, sizeof( stringLen ) );
		savefile->Write( background->GetName(), stringLen );
	} else {
		stringLen = 0;
		savefile->Write( &stringLen, sizeof( stringLen ) );
	}

}

/*
========================
idSimpleWindow::ReadFromSaveGame
========================
*/
void idSimpleWindow::ReadFromSaveGame( idFile *savefile ) {

	savefile->Read( &flags, sizeof( flags ) );
	savefile->Read( &drawRect, sizeof( drawRect ) );
	savefile->Read( &clientRect, sizeof( clientRect ) );
	savefile->Read( &textRect, sizeof( textRect ) );
	savefile->Read( &origin, sizeof( origin ) );
	savefile->Read( &fontNum, sizeof( fontNum ) );
	savefile->Read( &matScalex, sizeof( matScalex ) );
	savefile->Read( &matScaley, sizeof( matScaley ) );
	savefile->Read( &borderSize, sizeof( borderSize ) );
	savefile->Read( &textAlign, sizeof( textAlign ) );
	savefile->Read( &textAlignx, sizeof( textAlignx ) );
	savefile->Read( &textAligny, sizeof( textAligny ) );
	savefile->Read( &textShadow, sizeof( textShadow ) );

	text.ReadFromSaveGame( savefile );
	visible.ReadFromSaveGame( savefile );
	rect.ReadFromSaveGame( savefile );
	backColor.ReadFromSaveGame( savefile );
	matColor.ReadFromSaveGame( savefile );
	foreColor.ReadFromSaveGame( savefile );
	borderColor.ReadFromSaveGame( savefile );
	textScale.ReadFromSaveGame( savefile );
	rotate.ReadFromSaveGame( savefile );
	shear.ReadFromSaveGame( savefile );
	backGroundName.ReadFromSaveGame( savefile );

	int stringLen;

	savefile->Read( &stringLen, sizeof( stringLen ) );
	if ( stringLen > 0 ) {
		idStr backName;

		backName.Fill( ' ', stringLen );
		savefile->Read( &(backName)[0], stringLen );

		background = declManager->FindMaterial( backName );
		background->SetSort( SS_GUI );
	} else {
		background = NULL;
	}

}

/*
===============================
*/

size_t idSimpleWindow::Size() {
	size_t sz = sizeof(*this);
	sz += name.Size();
	sz += text.Size();
	sz += backGroundName.Size();
	return sz;
}

/*
================
idSimpleWindow::ReadFromDemoFile

HUMANHEAD: written from the Mac binary. Reads what WriteToDemoFile wrote:
fields missing from the mask get their defaults.
================
*/
void idSimpleWindow::ReadFromDemoFile( idDemoFile *f, bool rebuild ) {
	idRectangle r;
	idVec4 v;
	float fl;
	idVec2 v2;
	idStr str;

	f->Log( "--------------------------------------------\n" );
	str = "";
	int bits = 0;
	f->SetLog( true, "bitmask" );
	f->Read( &bits, sizeof( bits ) );
	if ( bits & DEMO_USE_LAST ) {
		f->Log( "** USING LAST VALUES **\n" );
	} else {
		flags = 0;
		fontNum = 0;
		matScalex = 1.0f;
		matScaley = 1.0f;
		borderSize = 0.0f;
		visible = true;
		textAlign = 0;
		textAlignx = 0.0f;
		textAligny = 0.0f;
		rotate = 0.0f;
		shear.Zero();
		textScale = 0.35f;
		backColor.Zero();
		foreColor = idVec4( 1.0f, 1.0f, 1.0f, 1.0f );
		matColor = idVec4( 1.0f, 1.0f, 1.0f, 1.0f );
		borderColor.Zero();
		backGroundName = "";
		textShadow = 0;
		rect = idRectangle( 0.0f, 0.0f, 640.0f, 480.0f );
		text = "";

		if ( bits & DEMO_VISIBLE ) {
			f->Log( "VISIBLE\n" );
			visible = true;
		} else {
			visible = false;
		}
		if ( bits & DEMO_BACKGROUND ) {
			f->SetLog( true, "background" );
			backGroundName = f->ReadHashString();
			if ( backGroundName.Length() ) {
				background = declManager->FindMaterial( backGroundName );
				background->SetSort( SS_GUI );
			}
			sprintf( str, "  background=%s\n", backGroundName.c_str() );
			f->Log( str );
		}
		if ( bits & DEMO_TEXT ) {
			f->SetLog( true, "text" );
			text = f->ReadHashString();
			sprintf( str, "  text=%s\n", text.c_str() );
			f->Log( str );
		}
		if ( bits & DEMO_RECT ) {
			f->SetLog( true, "rect" );
			f->Read( &r, sizeof( r ) );
			rect = r;
		} else {
			rect = idRectangle( 0.0f, 0.0f, 640.0f, 480.0f );
		}
		if ( bits & DEMO_FLAGS ) {
			f->SetLog( true, "flags" );
			f->Read( &flags, sizeof( flags ) );
		}
		if ( bits & DEMO_MATSCALE ) {
			f->SetLog( true, "matscale" );
			f->Read( &matScalex, sizeof( matScalex ) );
			f->Read( &matScaley, sizeof( matScaley ) );
		}
		if ( bits & DEMO_BORDER ) {
			f->SetLog( true, "borderstuff" );
			f->Read( &borderSize, sizeof( borderSize ) );
			f->Read( &v, sizeof( v ) );
			borderColor = v;
		}
		if ( bits & DEMO_BACKCOLOR ) {
			f->SetLog( true, "backcolor" );
			f->Read( &v, sizeof( v ) );
			backColor = v;
		}
		if ( bits & DEMO_MATCOLOR ) {
			f->SetLog( true, "matcolor" );
			f->Read( &v, sizeof( v ) );
			matColor = v;
		}
		if ( bits & DEMO_FORECOLOR ) {
			f->SetLog( true, "forecolor" );
			f->Read( &v, sizeof( v ) );
			foreColor = v;
		}
		if ( bits & DEMO_ROTATE ) {
			f->SetLog( true, "rotate" );
			f->Read( &fl, sizeof( fl ) );
			rotate = fl;
		}
		if ( bits & DEMO_SHEAR ) {
			f->SetLog( true, "shear" );
			f->Read( &v2, sizeof( v2 ) );
			shear = v2;
		}
		if ( bits & DEMO_FONTNUM ) {
			f->SetLog( true, "fontnum" );
			f->Read( &fontNum, sizeof( fontNum ) );
		}
		if ( bits & DEMO_TEXTALIGN ) {
			f->SetLog( true, "textalign" );
			f->Read( &textAlign, sizeof( textAlign ) );
		}
		if ( bits & DEMO_TEXTALIGNX ) {
			f->SetLog( true, "textalignx" );
			f->Read( &textAlignx, sizeof( textAlignx ) );
		}
		if ( bits & DEMO_TEXTALIGNY ) {
			f->SetLog( true, "textaligny" );
			f->Read( &textAligny, sizeof( textAligny ) );
		}
		if ( bits & DEMO_TEXTSHADOW ) {
			f->SetLog( true, "textshadow" );
			f->Read( &textShadow, sizeof( textShadow ) );
		}
		if ( bits & DEMO_TEXTSCALE ) {
			f->SetLog( true, "textscale" );
			f->Read( &fl, sizeof( fl ) );
			textScale = fl;
		}
	}
	f->Log( "\n" );
}

/*
================
idSimpleWindow::WriteToDemoFile

HUMANHEAD: written from the Mac binary. Writes a bitmask of the fields
that differ from their defaults, then those fields; USE_LAST when the
state is unchanged since the last frame.
================
*/
void idSimpleWindow::WriteToDemoFile( idDemoFile *f ) {
	idRectangle r;
	idRectangle defaultRect( 0.0f, 0.0f, 640.0f, 480.0f );
	idVec4 color;
	idVec2 v;
	float fl;

	if ( !demoState ) {
		demoState = new hhDemoState;
	}
	hhDemoState state;
	state.InitFromSimple( this );
	bool same = ( state == *demoState );
	*demoState = state;

	int bits = 0;
	if ( same ) {
		bits = DEMO_USE_LAST;
		f->Log( "State unchanged - Writing USE_LAST\n" );
	} else {
		if ( visible ) {
			bits |= DEMO_VISIBLE;
		}
		if ( backGroundName.Length() ) {
			bits |= DEMO_BACKGROUND;
		}
		if ( text.Length() ) {
			bits |= DEMO_TEXT;
		}
		if ( !( rect == defaultRect ) ) {
			bits |= DEMO_RECT;
		}
		if ( flags ) {
			bits |= DEMO_FLAGS;
		}
		if ( matScalex != 1.0f || matScaley != 1.0f ) {
			bits |= DEMO_MATSCALE;
		}
		color = borderColor;
		if ( borderSize != 0.0f || color != idVec4( 0.0f, 0.0f, 0.0f, 0.0f ) ) {
			bits |= DEMO_BORDER;
		}
		color = backColor;
		if ( color != idVec4( 0.0f, 0.0f, 0.0f, 0.0f ) ) {
			bits |= DEMO_BACKCOLOR;
		}
		color = matColor;
		if ( color != idVec4( 1.0f, 1.0f, 1.0f, 1.0f ) ) {
			bits |= DEMO_MATCOLOR;
		}
		color = foreColor;
		if ( color != idVec4( 1.0f, 1.0f, 1.0f, 1.0f ) ) {
			bits |= DEMO_FORECOLOR;
		}
		if ( rotate != 0.0f ) {
			bits |= DEMO_ROTATE;
		}
		if ( shear.x() != 0.0f || shear.y() != 0.0f ) {
			bits |= DEMO_SHEAR;
		}
		if ( fontNum ) {
			bits |= DEMO_FONTNUM;
		}
		if ( textAlign ) {
			bits |= DEMO_TEXTALIGN;
		}
		if ( textAlignx != 0.0f ) {
			bits |= DEMO_TEXTALIGNX;
		}
		if ( textAligny != 0.0f ) {
			bits |= DEMO_TEXTALIGNY;
		}
		if ( textShadow ) {
			bits |= DEMO_TEXTSHADOW;
		}
		if ( textScale != 0.35f ) {
			bits |= DEMO_TEXTSCALE;
		}
		if ( !( bits & DEMO_VISIBLE ) ) {
			bits = 0;
		}
	}

	f->SetLog( true, "bitmask" );
	f->Write( &bits, sizeof( bits ) );
	if ( bits & DEMO_BACKGROUND ) {
		f->SetLog( true, "background" );
		f->WriteHashString( backGroundName );
	}
	if ( bits & DEMO_TEXT ) {
		f->SetLog( true, "text" );
		f->WriteHashString( text.c_str() );
	}
	if ( bits & DEMO_RECT ) {
		f->SetLog( true, "rect" );
		r = rect;
		f->Write( &r, sizeof( r ) );
	}
	if ( bits & DEMO_FLAGS ) {
		f->SetLog( true, "flags" );
		f->Write( &flags, sizeof( flags ) );
	}
	if ( bits & DEMO_MATSCALE ) {
		f->SetLog( true, "matscale" );
		f->Write( &matScalex, sizeof( matScalex ) );
		f->Write( &matScaley, sizeof( matScaley ) );
	}
	if ( bits & DEMO_BORDER ) {
		f->SetLog( true, "borderstuff" );
		f->Write( &borderSize, sizeof( borderSize ) );
		color = borderColor;
		f->Write( &color, sizeof( color ) );
	}
	if ( bits & DEMO_BACKCOLOR ) {
		f->SetLog( true, "backcolor" );
		color = backColor;
		f->Write( &color, sizeof( color ) );
	}
	if ( bits & DEMO_MATCOLOR ) {
		f->SetLog( true, "matcolor" );
		color = matColor;
		f->Write( &color, sizeof( color ) );
	}
	if ( bits & DEMO_FORECOLOR ) {
		f->SetLog( true, "forecolor" );
		color = foreColor;
		f->Write( &color, sizeof( color ) );
	}
	if ( bits & DEMO_ROTATE ) {
		f->SetLog( true, "rotate" );
		fl = rotate;
		f->Write( &fl, sizeof( fl ) );
	}
	if ( bits & DEMO_SHEAR ) {
		f->SetLog( true, "shear" );
		v = shear;
		f->Write( &v, sizeof( v ) );
	}
	if ( bits & DEMO_FONTNUM ) {
		f->SetLog( true, "fontnum" );
		f->Write( &fontNum, sizeof( fontNum ) );
	}
	if ( bits & DEMO_TEXTALIGN ) {
		f->SetLog( true, "textalign" );
		f->Write( &textAlign, sizeof( textAlign ) );
	}
	if ( bits & DEMO_TEXTALIGNX ) {
		f->SetLog( true, "textalignx" );
		f->Write( &textAlignx, sizeof( textAlignx ) );
	}
	if ( bits & DEMO_TEXTALIGNY ) {
		f->SetLog( true, "textaligny" );
		f->Write( &textAligny, sizeof( textAligny ) );
	}
	if ( bits & DEMO_TEXTSHADOW ) {
		f->SetLog( true, "textshadow" );
		f->Write( &textShadow, sizeof( textShadow ) );
	}
	if ( bits & DEMO_TEXTSCALE ) {
		f->SetLog( true, "textscale" );
		fl = textScale;
		f->Write( &fl, sizeof( fl ) );
	}
}



/*
================
idSimpleWindow::StartWritingDemo

HUMANHEAD: written from the Mac binary
================
*/
void idSimpleWindow::StartWritingDemo( idDemoFile *demo ) {
	if ( demoState ) {
		delete demoState;
		demoState = NULL;
	}
}
