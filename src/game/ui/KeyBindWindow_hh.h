// HUMANHEAD: hhKeyBindWindow, written from the Mac binary (file name UNVERIFIED).
// A bind window with a group colour. sizeof == 0x42c.

#ifndef __KEYBINDWINDOW_HH_H__
#define __KEYBINDWINDOW_HH_H__

class idUserInterfaceLocal;

class hhKeyBindWindow : public idBindWindow {
public:
						hhKeyBindWindow( idUserInterfaceLocal *gui );
						hhKeyBindWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhKeyBindWindow();

	virtual void		SetDefaults( void );
	virtual idWinVar *	GetWinVarByName( const char *_name, bool winLookup = false, drawWin_t** owner = NULL );
	virtual bool		ParseInternalVar( const char *name, idParser *src );
	void				CommonInit();

private:
	idWinVec4			groupColor;			// 0x40c
};

#endif /* !__KEYBINDWINDOW_HH_H__ */
