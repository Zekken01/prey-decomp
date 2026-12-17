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

/*
 * The bundle has empty __constructor and __destructor sections, placed
 * between the first 4-byte literals (checkdisc.c) and the first __const
 * (hwid.c), so they came from this file; old GCC emitted them for some
 * files. Nothing is in them.
 */
asm( ".section __TEXT,__constructor\n\t.section __TEXT,__destructor\n\t.text" );

/* Platform ids the secheck code compares OperatingSystem against. */
const int OSX = 10;
const int OS9 = 9;
int OperatingSystem = 0;
