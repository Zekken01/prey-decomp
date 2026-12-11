// HUMANHEAD: hhButtonWindow, written from the Mac binary (file name UNVERIFIED).
// A window drawn as three slices (left edge, stretched middle, right edge),
// with hover variants of the slices and colours. sizeof == 0x424.

#ifndef __BUTTONWINDOW_HH_H__
#define __BUTTONWINDOW_HH_H__

class idUserInterfaceLocal;

class hhButtonWindow : public idWindow {
public:
						hhButtonWindow( idUserInterfaceLocal *gui );
						hhButtonWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhButtonWindow() {}

	virtual void		SetDefaults( void );
	virtual idWinVar *	GetWinVarByName( const char *_name, bool winLookup = false, drawWin_t** owner = NULL );
	virtual void		Draw( int time, float x, float y );
	virtual void		DrawBackground( const idRectangle &drawRect );
	virtual void		DrawBorderAndCaption( const idRectangle &drawRect );

protected:
	virtual bool		ParseInternalVar( const char *name, idParser *src );

private:
	void				CommonInit();

	const idMaterial *	leftMat;			// 0x3d8
	const idMaterial *	middleMat;			// 0x3dc
	const idMaterial *	rightMat;			// 0x3e0
	const idMaterial *	leftHoverMat;		// 0x3e4
	const idMaterial *	middleHoverMat;		// 0x3e8
	const idMaterial *	rightHoverMat;		// 0x3ec
	int					edgeWidth;			// 0x3f0
	idVec4				hoverBorderColor;	// 0x3f4
	idWinVec4			hoverMatColor;		// 0x404
};

#endif /* !__BUTTONWINDOW_HH_H__ */
