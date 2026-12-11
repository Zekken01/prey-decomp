// HUMANHEAD: hhCreditWindow, written from the Mac binary (file name UNVERIFIED).
// A spline window that restarts its timer once the credits scroll past the top.

#ifndef __CREDITWINDOW_HH_H__
#define __CREDITWINDOW_HH_H__

#include "SplineWindow_hh.h"

class hhCreditWindow : public hhSplineWindow {
public:
						hhCreditWindow( idUserInterfaceLocal *gui );
						hhCreditWindow( idDeviceContext *d, idUserInterfaceLocal *gui );
	virtual				~hhCreditWindow() {}

	virtual void		Redraw( float x, float y );
	virtual void		WriteToSaveGame( idFile *savefile );
	virtual void		ReadFromSaveGame( idFile *savefile );
	virtual void		RunNamedEvent( const char *eventName );
	virtual void		SetDefaults( void );
	virtual void		ResetSpline( void );

private:
	void				CommonInit();

	bool				enabled;			// 0x43e, in hhSplineWindow's tail padding
};

#endif /* !__CREDITWINDOW_HH_H__ */
