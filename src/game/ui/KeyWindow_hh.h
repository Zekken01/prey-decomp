// HUMANHEAD: hhKeyWindow, written from the Mac binary (file name UNVERIFIED).
// One key on the help screen's keyboard picture. It lights up while its key
// is held, or while the mouse is over its bind or title window.
// sizeof == 0x418.

#ifndef __KEYWINDOW_HH_H__
#define __KEYWINDOW_HH_H__

class idUserInterfaceLocal;

class hhKeyWindow : public idWindow {
public:
						hhKeyWindow( idUserInterfaceLocal *gui );
						hhKeyWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhKeyWindow();

	virtual idWinVar *	GetWinVarByName( const char *_name, bool winLookup = false, drawWin_t** owner = NULL );
	void				SetBinding( const char *binding );
	void				SetTitleWindow( idWindow *win );
	void				SetBindWindow( idWindow *win );
	virtual void		Draw( int time, float x, float y );
	virtual void		DrawBackground( const idRectangle &drawRect );
	virtual bool		ParseInternalVar( const char *name, idParser *src );
	virtual void		PostParse( void );
	void				CommonInit();
	virtual void		SetDefaults( void );
	void				SetMatColor( idVec4 color );
	virtual void		DrawBorderAndCaption( const idRectangle &drawRect );

private:
	const idMaterial *	downMat;			// 0x3d8: drawn while the key is held
	const idMaterial *	hoverMat;			// 0x3dc: drawn while hovering the bind or title window
	idWinStr			key;				// 0x3e0
	idWindow *			bindWindow;			// 0x410
	idWindow *			titleWindow;		// 0x414
};

#endif /* !__KEYWINDOW_HH_H__ */
