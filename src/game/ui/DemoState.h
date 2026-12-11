// HUMANHEAD: snapshot of a window's drawn state, used when recording gui demos.
// Written from the Mac binary; class name from its symbols, member names UNVERIFIED.

#ifndef __DEMOSTATE_H__
#define __DEMOSTATE_H__

class idWindow;
class idSimpleWindow;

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
