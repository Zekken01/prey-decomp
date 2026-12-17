/*
 * SecuROM for Mac: the preference store, through CFPreferences.
 * Decompiled from the __OINK bundle; names from its symbol table.
 */
#include "securom.h"

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

int initPreferencesFrameworkX( CFBundleRef bundle )
{
	return 1;
}

char *loadPreferenceX( const char *name, int *size )
{
	CFStringRef key;
	CFDataRef data;
	CFPropertyListRef value;
	unsigned char *buf;
	CFRange range;

	key = CFStringCreateWithCString( kCFAllocatorDefault, name, 0x600 );
	value = CFPreferencesCopyValue( key, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser,
		kCFPreferencesAnyHost );
	data = value;
	if ( data == 0 ) {
		return 0;
	}
	buf = malloc( CFDataGetLength( value ) );
	range.location = 0;
	range.length = CFDataGetLength( value );
	ignore( "te" );
	CFDataGetBytes( value, range, buf );
	*size = range.length;
	ignore( "te" );
	CFRelease( data );
	return (char *)buf;
}

OSErr storePreferenceX( const char *name, char *bytes, int size )
{
	CFStringRef key;
	CFDataRef data;

	key = CFStringCreateWithCString( kCFAllocatorDefault, name, 0x600 );
	data = CFDataCreate( kCFAllocatorDefault, (unsigned char *)bytes, size );
	ignore( "te" );
	CFPreferencesSetValue( key, data, kCFPreferencesAnyApplication, kCFPreferencesCurrentUser,
		kCFPreferencesAnyHost );
	return CFPreferencesSynchronize( kCFPreferencesAnyApplication, kCFPreferencesCurrentUser,
		kCFPreferencesAnyHost );
}

void scramble_message_N( void )
{
}

void descramble_message_N( void )
{
}

/* the drive's state, first in the bundle's data after MD5's padding */
unsigned int ActDriveCapsFlags = 0;
unsigned int CheckFlags = 0;
char DeviceDescriptor[64] SR_NATURAL_ALIGN( 1 ) = "/dev/rdisk1";
