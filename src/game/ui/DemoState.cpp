// HUMANHEAD: written from the Mac binary
#include "../idlib/precompiled.h"
#pragma hdrstop

#include "DeviceContext.h"
#include "Window.h"
#include "SimpleWindow.h"
#include "UserInterfaceLocal.h"
#include "DemoState.h"

/*
================
hhDemoState::InitFromWin
================
*/
void hhDemoState::InitFromWin( const idWindow *win ) {
	visible = win->visible;
	background = win->backGroundName.c_str();
	text = win->text.c_str();
	rect = win->rect;
	cursor = win->cursor;
	flags = win->flags;
	matScalex = win->matScalex;
	matScaley = win->matScaley;
	borderSize = win->borderSize;
	borderColor = win->borderColor;
	backColor = win->backColor;
	matColor = win->matColor;
	foreColor = win->foreColor;
	rotate = win->rotate;
	shear = win->shear;
	fontNum = win->fontNum;
	textAlign = win->textAlign;
	textAlignx = win->textAlignx;
	textAligny = win->textAligny;
	textShadow = win->textShadow;
	textScale = win->textScale;
}

/*
================
hhDemoState::InitFromSimple
================
*/
void hhDemoState::InitFromSimple( const idSimpleWindow *win ) {
	visible = win->visible;
	background = win->backGroundName.c_str();
	text = win->text.c_str();
	rect = win->rect;
	cursor = 0;
	flags = win->flags;
	matScalex = win->matScalex;
	matScaley = win->matScaley;
	borderSize = win->borderSize;
	borderColor = win->borderColor;
	backColor = win->backColor;
	matColor = win->matColor;
	foreColor = win->foreColor;
	rotate = win->rotate;
	shear = win->shear;
	fontNum = win->fontNum;
	textAlign = win->textAlign;
	textAlignx = win->textAlignx;
	textAligny = win->textAligny;
	textShadow = win->textShadow;
	textScale = win->textScale;
}

/*
================
hhDemoState::operator==
================
*/
bool hhDemoState::operator==( const hhDemoState &other ) {
	return visible == other.visible &&
		rect == other.rect &&
		backColor == other.backColor &&
		matColor == other.matColor &&
		foreColor == other.foreColor &&
		borderColor == other.borderColor &&
		textScale == other.textScale &&
		text == other.text &&
		background == other.background &&
		flags == other.flags &&
		matScalex == other.matScalex &&
		matScaley == other.matScaley &&
		borderSize == other.borderSize &&
		textAlignx == other.textAlignx &&
		textAligny == other.textAligny &&
		rotate == other.rotate &&
		shear == other.shear &&
		textShadow == other.textShadow &&
		fontNum == other.fontNum &&
		cursor == other.cursor &&
		textAlign == other.textAlign;
}

/*
================
hhDemoState::operator=
================
*/
hhDemoState &hhDemoState::operator=( const hhDemoState &other ) {
	visible = other.visible;
	rect = other.rect;
	backColor = other.backColor;
	matColor = other.matColor;
	foreColor = other.foreColor;
	borderColor = other.borderColor;
	textScale = other.textScale;
	text = other.text;
	background = other.background;
	flags = other.flags;
	matScalex = other.matScalex;
	matScaley = other.matScaley;
	borderSize = other.borderSize;
	textAlignx = other.textAlignx;
	textAligny = other.textAligny;
	rotate = other.rotate;
	shear = other.shear;
	textShadow = other.textShadow;
	fontNum = other.fontNum;
	cursor = other.cursor;
	textAlign = other.textAlign;
	return *this;
}

/*
================
hhDemoState::InitFromDefault
================
*/
void hhDemoState::InitFromDefault( void ) {
	idWindow *win = new idWindow( NULL, NULL );
	InitFromWin( win );
	delete win;
}
