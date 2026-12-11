// HUMANHEAD: snapshot of a window's drawn state, used when recording gui demos.
// Written from the Mac binary; class name from its symbols, member names UNVERIFIED.

#ifndef __DEMOSTATE_H__
#define __DEMOSTATE_H__

class idWindow;
class idSimpleWindow;

// HUMANHEAD: bits of the demo state mask written by WriteToDemoFile; names UNVERIFIED
const int DEMO_VISIBLE		= 0x00000001;
const int DEMO_BACKGROUND	= 0x00000002;
const int DEMO_RECT			= 0x00000004;
const int DEMO_CURSOR		= 0x00000008;	// UNVERIFIED name: idWindow only
const int DEMO_FLAGS		= 0x00000010;
const int DEMO_MATSCALE		= 0x00000020;
const int DEMO_BORDER		= 0x00000040;
const int DEMO_BACKCOLOR	= 0x00000080;
const int DEMO_MATCOLOR		= 0x00000100;
const int DEMO_FORECOLOR	= 0x00000200;
const int DEMO_ROTATE		= 0x00000400;
const int DEMO_SHEAR		= 0x00000800;
const int DEMO_TEXT			= 0x00001000;
const int DEMO_FONTNUM		= 0x00002000;
const int DEMO_TEXTALIGN	= 0x00004000;
const int DEMO_TEXTALIGNX	= 0x00008000;
const int DEMO_TEXTALIGNY	= 0x00010000;
const int DEMO_TEXTSHADOW	= 0x00020000;
const int DEMO_TEXTSCALE	= 0x00040000;
const int DEMO_USE_LAST		= 0x10000000;

class hhDemoState {
public:
	void			InitFromWin( const idWindow *win );
	void			InitFromSimple( const idSimpleWindow *win );
	void			InitFromDefault( void );

	bool			operator==( const hhDemoState &other );
	hhDemoState &	operator=( const hhDemoState &other );

	bool			visible;
	idRectangle		rect;
	idVec4			backColor;
	idVec4			matColor;
	idVec4			foreColor;
	idVec4			borderColor;
	float			textScale;
	idStr			text;
	idStr			background;
	int				flags;
	float			matScalex;
	float			matScaley;
	float			borderSize;
	float			textAlignx;
	float			textAligny;
	float			rotate;
	idVec2			shear;
	unsigned char	textShadow;
	unsigned char	fontNum;
	unsigned char	cursor;
	unsigned char	textAlign;
};

#endif /* !__DEMOSTATE_H__ */
