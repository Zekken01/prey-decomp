// HUMANHEAD: hhSuperWindow, written from the Mac binary (file name UNVERIFIED).
// A frame window: corner, side and top materials around an inset background.
// sizeof == 0x404.

#ifndef __SUPERWINDOW_HH_H__
#define __SUPERWINDOW_HH_H__

class idUserInterfaceLocal;

class hhSuperWindow : public idWindow {
public:
						hhSuperWindow( idUserInterfaceLocal *gui );
						hhSuperWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhSuperWindow() {}

	virtual void		Draw( int time, float x, float y );
	virtual void		DrawBackground( const idRectangle &drawRect );

protected:
	virtual bool		ParseInternalVar( const char *name, idParser *src );

private:
	void				CommonInit();

	const idMaterial *	cornerMat;			// 0x3d8
	const idMaterial *	leftMat;			// 0x3dc
	const idMaterial *	topMat;				// 0x3e0
	int					cornerWidth;		// 0x3e4, names of the size fields UNVERIFIED
	int					cornerHeight;		// 0x3e8
	int					edgeWidth;			// 0x3ec
	int					edgeHeight;			// 0x3f0
	idVec4				margins;			// 0x3f4: left, right, top, bottom
};

#endif /* !__SUPERWINDOW_HH_H__ */
