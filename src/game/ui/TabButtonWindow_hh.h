// HUMANHEAD: hhTabButtonWindow, written from the Mac binary (file name UNVERIFIED).
// The button a hhTabControlWindow creates for each of its tabs. sizeof == 0x444.

#ifndef __TABBUTTONWINDOW_HH_H__
#define __TABBUTTONWINDOW_HH_H__

class idUserInterfaceLocal;
class hhTabControlWindow;

class hhTabButtonWindow : public hhButtonWindow {
public:
						hhTabButtonWindow( idUserInterfaceLocal *gui );
						hhTabButtonWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhTabButtonWindow();

	virtual void		SetDefaults( void );
	virtual void		Redraw( float x, float y );
	virtual void		Draw( int time, float x, float y );
	virtual void		DrawBackground( const idRectangle &drawRect );
	virtual bool		RunScript( int n );

	hhTabControlWindow *GetController( void );
	void				SetActive( bool b );

protected:
	virtual bool		ParseInternalVar( const char *name, idParser *src );

private:
	void				CommonInit();

	const idMaterial *	activeLeftMat;		// 0x424
	const idMaterial *	activeMiddleMat;	// 0x428
	const idMaterial *	activeRightMat;		// 0x42c
	idVec4				activeColor;		// 0x430
	bool				active;				// 0x440
	bool				horizontal;			// 0x441
};

#endif /* !__TABBUTTONWINDOW_HH_H__ */
