// HUMANHEAD: hhTabWindow, written from the Mac binary (file name UNVERIFIED).
// One page of a hhTabControlWindow. Holds the look of its tab button, which
// the control copies into the button through a dictionary. sizeof == 0x4d0.

#ifndef __TABWINDOW_HH_H__
#define __TABWINDOW_HH_H__

class idUserInterfaceLocal;
class hhTabControlWindow;

class hhTabWindow : public idWindow {
public:
						hhTabWindow( idUserInterfaceLocal *gui );
						hhTabWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhTabWindow();

	virtual void		SetDefaults( void );
	virtual void		DrawBackground( const idRectangle &drawRect );

	hhTabControlWindow *GetController( void );
	void				SetActive( bool b );
	void				FillDictionaryWithButtonProperties( idDict &dict );

protected:
	virtual bool		ParseInternalVar( const char *name, idParser *src );

private:
	void				CommonInit();

	idStr				leftMat;			// 0x3d8
	idStr				middleMat;			// 0x3f8
	idStr				rightMat;			// 0x418
	idStr				activeLeftMat;		// 0x438
	idStr				activeMiddleMat;	// 0x458
	idStr				activeRightMat;		// 0x478
	int					edgeWidth;			// 0x498
	idVec4				hoverMatColor;		// 0x49c
	idVec4				activeColor;		// 0x4ac
	idVec4				seperatorLines;		// 0x4bc: left, right, top, bottom
	bool				seperatorMargin;	// 0x4cc: margins applied when false (UNVERIFIED meaning)
};

#endif /* !__TABWINDOW_HH_H__ */
