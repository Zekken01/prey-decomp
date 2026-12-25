/*
===========================================================================

Logitech keyboard display interface, as the game's Windows version uses it.
Structures and entry points of Logitech's LCD library, version 1.

===========================================================================
*/

#ifndef __LGLCD_H__
#define __LGLCD_H__

#ifdef __cplusplus
extern "C" {
#endif

#define LGLCD_BMP_FORMAT_160x43x1		0x00000001
#define LGLCD_BMP_WIDTH					160
#define LGLCD_BMP_HEIGHT				43

#define LGLCD_PRIORITY_NORMAL			128
#define LGLCD_PRIORITY_ALERT			255

typedef DWORD (WINAPI *lgLcdOnConfigureCB)( int connection, const PVOID context );
typedef DWORD (WINAPI *lgLcdOnSoftButtonsCB)( int device, DWORD buttons, const PVOID context );

typedef struct {
	DWORD					Width;
	DWORD					Height;
	DWORD					Bpp;
	DWORD					NumSoftButtons;
} lgLcdDeviceDesc;

typedef struct {
	DWORD					Format;
} lgLcdBitmapHeader;

typedef struct {
	lgLcdBitmapHeader		hdr;
	BYTE					pixels[LGLCD_BMP_WIDTH * LGLCD_BMP_HEIGHT];
} lgLcdBitmap160x43x1;

typedef struct {
	lgLcdOnConfigureCB		configCallback;
	PVOID					configContext;
} lgLcdConfigureContext;

typedef struct {
	LPCSTR					appFriendlyName;
	BOOL					isPersistent;
	BOOL					isAutostartable;
	lgLcdConfigureContext	onConfigure;
	int						connection;
} lgLcdConnectContext;

typedef struct {
	lgLcdOnSoftButtonsCB	softbuttonsChangedCallback;
	PVOID					softbuttonsChangedContext;
} lgLcdSoftbuttonsChangedContext;

typedef struct {
	int						connection;
	int						index;
	lgLcdSoftbuttonsChangedContext	onSoftbuttonsChanged;
	int						device;
} lgLcdOpenContext;

DWORD WINAPI lgLcdInit( void );
DWORD WINAPI lgLcdDeInit( void );
DWORD WINAPI lgLcdConnect( lgLcdConnectContext *ctx );
DWORD WINAPI lgLcdDisconnect( int connection );
DWORD WINAPI lgLcdEnumerate( int connection, int index, lgLcdDeviceDesc *description );
DWORD WINAPI lgLcdOpen( lgLcdOpenContext *ctx );
DWORD WINAPI lgLcdClose( int device );
DWORD WINAPI lgLcdUpdateBitmap( int device, const lgLcdBitmapHeader *bitmap, DWORD priority );

#ifdef __cplusplus
}
#endif

#endif /* !__LGLCD_H__ */
