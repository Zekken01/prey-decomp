/*
 * SecuROM for Mac: the device layer's dispatch table, framework loading
 * and string helpers.
 * Decompiled from the __OINK bundle; names from its symbol table.
 */
#include "securom.h"

Boolean ( *initDevices )( void );
Boolean ( *hasMoreDevices )( void );
Boolean ( *nextDevice )( void );
Boolean ( *doReadDevice )( unsigned char *buf, int sector, int count );
Boolean ( *closeDeviceProc )( void );
void ( *getSector16Device )( unsigned char *buf );
Boolean ( *hasReadDeviceProc )( void );
int ( *getStartBlockProc )( void );
int ( *CheckIfDVDProc )( void );
int ( *getInterfaceProc )( void );
CFBundleRef theOSXSystemBundle;

static char gEnc2StrBuf[4096];

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

static OSErr CreateFrameworkBundleFromName( CFStringRef theFrameworkName, CFBundleRef *theBundle )
{
	OSErr err;
	CFURLRef baseURL;
	CFURLRef bundleURL;
	FSRef frameworksFolderRef;

	err = FSFindFolder( -32767, 'fram', 0, &frameworksFolderRef );
	if ( err == 0 ) {
		baseURL = CFURLCreateFromFSRef( kCFAllocatorSystemDefault, &frameworksFolderRef );
		if ( baseURL != 0 ) {
			bundleURL = CFURLCreateCopyAppendingPathComponent( kCFAllocatorSystemDefault, baseURL, theFrameworkName, 0 );
			CFRelease( baseURL );
			if ( bundleURL != 0 ) {
				*theBundle = CFBundleCreate( kCFAllocatorSystemDefault, bundleURL );
				CFBundleLoadExecutable( *theBundle );
				CFBundleUnloadExecutable( *theBundle );
				CFRelease( bundleURL );
			}
		}
	}
	return err;
}

int initReadFramework( void )
{
	OSErr err;
	Boolean loaded;

	err = CreateFrameworkBundleFromName( CFSTR( "System.framework" ), &theOSXSystemBundle );
	if ( err == 0 && theOSXSystemBundle != 0 ) {
		loaded = CFBundleLoadExecutable( theOSXSystemBundle );
		if ( loaded ) {
			initReadFrameworkX( theOSXSystemBundle );
			initDevices = initReadDevicesX;
			hasMoreDevices = hasMoreReadDevicesX;
			nextDevice = nextReadDeviceX;
			doReadDevice = doReadX;
			closeDeviceProc = closeDeviceX;
			getSector16Device = getSector16X;
			hasReadDeviceProc = hasReadDeviceX;
			getStartBlockProc = getStartBlockX;
			CheckIfDVDProc = CheckIfDVDX;
			getInterfaceProc = getInterfaceX;
		}
	}
	return 0;
}

int finalizeReadFramework( void )
{
	return 1;
}

Boolean initReadDevices( void )
{
	return initDevices();
}

Boolean closeDevice( void )
{
	return closeDeviceProc();
}

Boolean hasReadDevice( void )
{
	return hasReadDeviceProc();
}

Boolean hasMoreReadDevices( void )
{
	return hasMoreDevices();
}

Boolean nextReadDevice( void )
{
	return nextDevice();
}

Boolean doRead( unsigned char *buf, int sector, int count )
{
	return doReadDevice( buf, sector, count );
}

void getSector16( unsigned char *buf )
{
	getSector16Device( buf );
}

int getStartBlock( void )
{
	return getStartBlockProc();
}

int getInterface( void )
{
	return getInterfaceProc();
}

Boolean CheckIfDVD( void )
{
	return CheckIfDVDProc();
}

char *pascal2cstring( unsigned char *s )
{
	char *c;
	int len;

	len = (char)s[0];
	c = malloc( len + 1 );
	memset( c, 0, len + 1 );
	strncpy( c, (char *)&s[1], len );
	return c;
}

unsigned char *cstring2pascal( char *s )
{
	unsigned char *p;

	p = malloc( strlen( s ) + 1 );
	p[0] = strlen( s );
	memcpy( p + 1, s, strlen( s ) );
	return p;
}

char *enc2strNew_r( unsigned char *enc, char *out, int size )
{
	int i;
	int len;
	unsigned char *src;
	int n;
	unsigned char buf[4096];

	src = enc + 4;
	len = *(int *)enc;
	if ( len > 0xfff || len < 0 ) {
		return (char *)enc;
	}
	memset( buf, 0, sizeof( buf ) );
	memcpy( buf, src, len );
	for ( i = len - 2; i >= 0; i-- ) {
		buf[i] = buf[i] ^ buf[i + 1];
	}
	n = len + 1;
	if ( n > size ) {
		n = size;
	}
	memcpy( out, buf, n );
	return out;
}

char *enc2strNew( unsigned char *enc )
{
	return enc2strNew_r( enc, gEnc2StrBuf, 4096 );
}

/*
 * The bundle has empty __constructor and __destructor sections, placed
 * between the first 4-byte literals (checkdisc.c) and the first __const
 * (hwid.c), so they came from this file; old GCC emitted them for some
 * files. Nothing is in them.
 */
asm( ".section __TEXT,__constructor\n\t.section __TEXT,__destructor\n\t.text" );
