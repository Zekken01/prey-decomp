/*
 * SecuROM for Mac: the record SecuROM keeps in the user's preferences
 * ("SecuROM_i386"): a chain of tagged blocks, each with a size and a
 * checksum of its data.
 * Decompiled from the __OINK bundle; names from its symbol table.
 */
#include "securom.h"

char *( *loadPreferenceProc )( const char *name, int *size );
OSErr ( *storePreferenceProc )( const char *name, char *data, int size );
char *preference;
char *pos;
int prefsize;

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
				CFRelease( bundleURL );
			}
		}
	}
	return err;
}

int initPreferencesFramework( void )
{
	OSErr err;
	Boolean loaded;
	CFBundleRef bundle;

	err = CreateFrameworkBundleFromName( CFSTR( "System.framework" ), &bundle );
	if ( err == 0 && bundle != 0 ) {
		loaded = CFBundleLoadExecutable( bundle );
		if ( loaded ) {
			initPreferencesFrameworkX( bundle );
			loadPreferenceProc = loadPreferenceX;
			storePreferenceProc = storePreferenceX;
		}
	}
	return 0;
}

static int calc_checksum( char *data, int size )
{
	int sum = 0;

	ignore( "te" );
	sum = GetDwordCheckSum( data, size );
	ignore( "te" );
	return sum;
}

char *loadPreference( const char *name, int *size )
{
	return loadPreferenceProc( name, size );
}

OSErr storePreference( const char *name, char *data, int size )
{
	return storePreferenceProc( name, data, size );
}

int storePreferences( void )
{
	int sum;
	int err;

	sum = calc_checksum( pos + 12, *(int *)( pos + 4 ) - 12 );
	ignore( "te" );
	*(int *)( pos + 8 ) = sum;
	ignore( "te" );
	err = storePreference( "SecuROM_i386", preference, prefsize );
	ignore( "te" );
	return err;
}

int *loadPreferences( void )
{
	int *size;

	initPreferencesFramework();
	preference = loadPreference( "SecuROM_i386", &prefsize );
	pos = preference;
	if ( preference ) {
		ignore( "te" );
		while ( pos - preference < prefsize ) {
			if ( pos - preference > 8 ) {
				break;
			}
			ignore( "te" );
			if ( *(int *)pos == 0 ) {
				ignore( "te" );
				if ( pos - preference > *(int *)( pos + 4 ) ) {
					break;
				}
				if ( *(int *)( pos + 8 ) == calc_checksum( pos + 12, *(int *)( pos + 4 ) - 12 ) ) {
					ignore( "te" );
					return (int *)( pos + 12 );
				}
				ignore( "te" );
				break;
			}
			pos += *(int *)( pos + 4 );
		}
		ignore( "te" );
		free( preference );
	}
	ignore( "te" );
	preference = malloc( 0x3dc );
	pos = preference;
	memset( preference, 0, 0x3dc );
	size = (int *)( pos + 4 );
	*size = 0x3dc;
	ignore( "te" );
	prefsize = 0x3dc;
	return (int *)( pos + 12 );
}
