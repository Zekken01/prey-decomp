// HUMANHEAD: hhSplineWindow, written from the Mac binary (file name UNVERIFIED).
// Draws its text along a spline with fading trails. sizeof == 0x440.

#ifndef __SPLINEWINDOW_HH_H__
#define __SPLINEWINDOW_HH_H__

class idUserInterfaceLocal;

class hhSplineWindow : public idWindow {
public:
						hhSplineWindow( idUserInterfaceLocal *gui );
						hhSplineWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhSplineWindow();

	virtual idWinVar *	GetWinVarByName( const char *_name, bool winLookup = false, drawWin_t** owner = NULL );
	virtual void		Redraw( float x, float y );
	virtual void		Draw( int time, float x, float y );
	virtual void		WriteToSaveGame( idFile *savefile );
	virtual void		ReadFromSaveGame( idFile *savefile );
	virtual void		SetDefaults( void );
	virtual bool		ParseInternalVar( const char *name, idParser *src );
	virtual void		ResetSpline( void );
	virtual void		Enable( void ) {}

	void				StopSpline( void );
	void				StartSplineIn( void );
	void				UpdateCalls( void );

private:
	void				CommonInit();

	idWinBool			onStart;			// 0x3d8
	idWinBool			onCallReset;		// 0x3e8
	idWinBool			onCallEnable;		// 0x3f8
	idWinBool			onCallDisable;		// 0x408
	idWinBool			splineIn;			// 0x418
	float				startTime;			// 0x428
	float				duration;			// 0x42c
	float				trailOffset;		// 0x430
	int					trails;				// 0x434
	int					splinePoints;		// 0x438
	bool				active;				// 0x43c
	bool				done;				// 0x43d
};

#endif /* !__SPLINEWINDOW_HH_H__ */
