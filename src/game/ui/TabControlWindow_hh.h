// HUMANHEAD: hhTabControlWindow, written from the Mac binary (file name UNVERIFIED).
// Owns a set of tab windows and creates one hhTabButtonWindow per tab.
// sizeof == 0x430.

#ifndef __TABCONTROLWINDOW_HH_H__
#define __TABCONTROLWINDOW_HH_H__

class idUserInterfaceLocal;

class hhTabControlWindow : public idWindow {
	friend class hhTabButtonWindow;
	friend class hhTabWindow;
public:
						hhTabControlWindow( idUserInterfaceLocal *gui );
						hhTabControlWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhTabControlWindow();

	virtual void		SetDefaults( void );
	virtual idWinVar *	GetWinVarByName( const char *_name, bool winLookup = false, drawWin_t** owner = NULL );
	float				GetTabWidth( void );
	virtual bool		ParseInternalVar( const char *name, idParser *src );
	void				CalculateTabWidth( const idRectangle &drawRect );
	int					GetButtonIndex( idWindow *button );
	int					GetTabIndex( idWindow *tab );
	idRectangle			GetButtonRect( idWindow *button );
	void				ActivateTab( int tab );
	virtual void		RegisterTab( idWindow *tab );
	void				CommonInit();
	virtual void		PostParse( void );
	virtual void		HandleBuddyUpdate( idWindow *buddy );
	virtual void		DrawBackground( const idRectangle &drawRect );

private:

	float				tabWidth;			// 0x3d8
	int					tabHeight;			// 0x3dc
	idWinInt			activeTab;			// 0x3e0
	idList<idWindow*>	tabs;				// 0x3f4
	idList<idWindow*>	buttons;			// 0x404
	idVec4				sepColor;			// 0x414
	bool				horizontal;			// 0x424
	idVec2				tabMargins;			// 0x428
};

#endif /* !__TABCONTROLWINDOW_HH_H__ */
