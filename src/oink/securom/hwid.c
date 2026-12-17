/*
 * SecuROM for Mac: the hardware ID (MAC address, serial number and
 * FireWire GUID, each hashed with MD5), read through IOKit functions
 * looked up at run time.
 * Decompiled from the __OINK bundle; names from its symbol table. The
 * IOKit names are stored encoded (see enc2strNew).
 */
#include "securom.h"

/* "IOKit.framework" */
#define ENC_IOKIT_FRAMEWORK "\x0f\x00\x00\x00\x06\x04\x22\x1d\x5a\x48\x14\x13\x0c\x08\x12\x18\x1d\x19\x6b"
/* "IOObjectRelease" */
#define ENC_IOOBJECTRELEASE "\x0f\x00\x00\x00\x06\x00\x2d\x08\x0f\x06\x17\x26\x37\x09\x09\x04\x12\x16\x65"
/* "IORegistryEntryCreateCFProperty" */
#define ENC_IOREGISTRYENTRYCREATECFPROPERTY "\x1f\x00\x00\x00\x06\x1d\x37\x02\x0e\x1a\x07\x06\x0b\x3c\x2b\x1a\x06\x0b\x3a\x31\x17\x04\x15\x11\x26\x05\x16\x22\x1d\x1f\x15\x17\x06\x0d\x79"
/* "IOIteratorNext" */
#define ENC_IOITERATORNEXT "\x0e\x00\x00\x00\x06\x06\x3d\x11\x17\x13\x15\x1b\x1d\x3c\x2b\x1d\x0c\x74"
/* "IOServiceGetMatchingServices" */
#define ENC_IOSERVICEGETMATCHINGSERVICES "\x1c\x00\x00\x00\x06\x1c\x36\x17\x04\x1f\x0a\x06\x22\x22\x11\x39\x2c\x15\x17\x0b\x01\x07\x09\x34\x36\x17\x04\x1f\x0a\x06\x16\x73"
/* "IOServiceMatching" */
#define ENC_IOSERVICEMATCHING "\x11\x00\x00\x00\x06\x1c\x36\x17\x04\x1f\x0a\x06\x28\x2c\x15\x17\x0b\x01\x07\x09\x67"
/* "IOMasterPort" */
#define ENC_IOMASTERPORT "\x0c\x00\x00\x00\x06\x02\x2c\x12\x07\x11\x17\x22\x3f\x1d\x06\x74"
/* "IORegistryEntryGetName" */
#define ENC_IOREGISTRYENTRYGETNAME "\x16\x00\x00\x00\x06\x1d\x37\x02\x0e\x1a\x07\x06\x0b\x3c\x2b\x1a\x06\x0b\x3e\x22\x11\x3a\x2f\x0c\x08\x65"
/* "IORegistryEntryGetParentEntry" */
#define ENC_IOREGISTRYENTRYGETPARENTENTRY "\x1d\x00\x00\x00\x06\x1d\x37\x02\x0e\x1a\x07\x06\x0b\x3c\x2b\x1a\x06\x0b\x3e\x22\x11\x24\x31\x13\x17\x0b\x1a\x31\x2b\x1a\x06\x0b\x79"
/* "IOPlatformExpertDevice" */
#define ENC_IOPLATFORMEXPERTDEVICE "\x16\x00\x00\x00\x06\x1f\x3c\x0d\x15\x12\x09\x1d\x1f\x28\x3d\x08\x15\x17\x06\x30\x21\x13\x1f\x0a\x06\x65"
/* "serial-number" */
#define ENC_SERIAL_NUMBER "\x0d\x00\x00\x00\x16\x17\x1b\x08\x0d\x41\x43\x1b\x18\x0f\x07\x17\x72"
/* "IOFireWireLocalNode" */
#define ENC_IOFIREWIRELOCALNODE "\x13\x00\x00\x00\x06\x09\x2f\x1b\x17\x32\x3e\x1b\x17\x29\x23\x0c\x02\x0d\x22\x21\x0b\x01\x65"
/* "GUID" */
#define ENC_GUID "\x04\x00\x00\x00\x12\x1c\x0d\x44"

static kern_return_t ( *IOObjectReleaseProc )( io_object_t object );
static CFTypeRef ( *IORegistryEntryCreateCFPropertyProc )( io_registry_entry_t entry, CFStringRef key,
	CFAllocatorRef allocator, unsigned int options );
static io_object_t ( *IOIteratorNextProc )( io_iterator_t iterator );
static kern_return_t ( *IOServiceGetMatchingServicesProc )( mach_port_t masterPort, CFDictionaryRef matching,
	io_iterator_t *existing );
static CFMutableDictionaryRef ( *IOServiceMatchingProc )( const char *name );
static kern_return_t ( *IOMasterPortProc )( mach_port_t bootstrapPort, mach_port_t *masterPort );
static kern_return_t ( *IORegistryEntryGetNameProc )( io_registry_entry_t entry, io_name_t name );
static kern_return_t ( *IORegistryEntryGetParentEntryProc )( io_registry_entry_t entry, const char *plane,
	io_registry_entry_t *parent );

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

static void *GetFunctionPointerForName( CFBundleRef bundle, CFStringRef name )
{
	void *proc;

	proc = CFBundleGetFunctionPointerForName( bundle, name );
	if ( proc == 0 ) {
		ignore( "te" );
		exit( 1 );
	}
	return proc;
}

static void initFramework( void )
{
	CFBundleRef bundle = 0;
	OSErr err;
	Boolean loaded;

	err = CreateFrameworkBundleFromName( enc2cfstrNew( ENC_IOKIT_FRAMEWORK ), &bundle );
	if ( err == 0 && bundle != 0 ) {
		loaded = CFBundleLoadExecutable( bundle );
		if ( loaded ) {
			IOObjectReleaseProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOOBJECTRELEASE ) );
			IORegistryEntryCreateCFPropertyProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOREGISTRYENTRYCREATECFPROPERTY ) );
			IOIteratorNextProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOITERATORNEXT ) );
			IOServiceGetMatchingServicesProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOSERVICEGETMATCHINGSERVICES ) );
			IOServiceMatchingProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOSERVICEMATCHING ) );
			IOMasterPortProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOMASTERPORT ) );
			IORegistryEntryGetNameProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOREGISTRYENTRYGETNAME ) );
			IORegistryEntryGetParentEntryProc = GetFunctionPointerForName( bundle, enc2cfstrNew( ENC_IOREGISTRYENTRYGETPARENTENTRY ) );
		}
	}
}

static void getKey( unsigned char *data, int len, MD5_CTX *ctx )
{
	MD5Init( ctx );
	MD5Update( ctx, data, (unsigned short)len );
	MD5Final( ctx );
}

static kern_return_t serial_number( io_iterator_t *iter, unsigned char *out )
{
	kern_return_t kr;
	io_object_t service;
	CFIndex len;
	CFDataRef data;
	CFMutableDictionaryRef classes;
	int keyLen = 60;
	mach_port_t masterPort;
	io_name_t name;
	MD5_CTX ctx;
	unsigned char buf[60];

	kr = IOMasterPortProc( 0, &masterPort );
	if ( kr != 0 ) {
		ignore( "te" );
		return kr;
	}
	classes = CFDictionaryCreateMutable( kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks );
	if ( classes == 0 ) {
		ignore( "te" );
	} else {
		CFDictionarySetValue( classes, CFSTR( "IOProviderClass" ), enc2cfstrNew( ENC_IOPLATFORMEXPERTDEVICE ) );
		kr = IOServiceGetMatchingServicesProc( masterPort, classes, iter );
		if ( kr != 0 ) {
			ignore( "te" );
		}
		if ( kr != 0 ) {
			ignore( "te" );
		}
		while ( ( service = IOIteratorNextProc( *iter ) ) != 0 ) {
			IORegistryEntryGetNameProc( service, name );
			data = IORegistryEntryCreateCFPropertyProc( service, enc2cfstrNew( ENC_SERIAL_NUMBER ), kCFAllocatorDefault, 0 );
			len = CFDataGetLength( data );
			if ( len > keyLen ) {
				CFDataGetBytes( data, CFRangeMake( 0, keyLen ), buf );
				getKey( buf, keyLen, &ctx );
			} else {
				CFDataGetBytes( data, CFRangeMake( 0, len ), buf );
				getKey( buf, len, &ctx );
			}
		}
	}
	memcpy( out, ctx.digest, 16 );
	return kr;
}

static kern_return_t firewire_guid( io_iterator_t *iter, unsigned char *out )
{
	kern_return_t kr;
	io_object_t service;
	CFMutableDictionaryRef classes;
	CFTypeRef number;
	io_name_t name;
	mach_port_t masterPort;
	unsigned char unused[232];
	char guid[8];
	MD5_CTX ctx;

	kr = IOMasterPortProc( 0, &masterPort );
	if ( kr != 0 ) {
		ignore( "te" );
		return kr;
	}
	classes = CFDictionaryCreateMutable( kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks );
	if ( classes == 0 ) {
		ignore( "te" );
	} else {
		CFDictionarySetValue( classes, CFSTR( "IONameMatch" ), enc2cfstrNew( ENC_IOFIREWIRELOCALNODE ) );
		CFDictionarySetValue( classes, CFSTR( "IOProviderClass" ), enc2cfstrNew( ENC_IOFIREWIRELOCALNODE ) );
	}
	kr = IOServiceGetMatchingServicesProc( masterPort, classes, iter );
	if ( kr != 0 ) {
		ignore( "te" );
	}
	if ( kr != 0 ) {
		ignore( "te" );
	}
	while ( ( service = IOIteratorNextProc( *iter ) ) != 0 ) {
		IORegistryEntryGetNameProc( service, name );
		number = IORegistryEntryCreateCFPropertyProc( service, enc2cfstrNew( ENC_GUID ), kCFAllocatorDefault, 0 );
		CFNumberGetValue( (CFNumberRef)number, 4, guid );
		getKey( (unsigned char *)guid, 8, &ctx );
		memcpy( out, ctx.digest, 16 );
	}
	return kr;
}

static kern_return_t FindEthernetInterfaces( io_iterator_t *matchingServices )
{
	kern_return_t kernResult;
	CFMutableDictionaryRef matchingDict;
	CFMutableDictionaryRef propertyMatchDict;
	mach_port_t masterPort;

	kernResult = IOMasterPortProc( 0, &masterPort );
	if ( kernResult != 0 ) {
		ignore( "te" );
		return kernResult;
	}
	matchingDict = IOServiceMatchingProc( "IOEthernetInterface" );
	if ( matchingDict == 0 ) {
		ignore( "te" );
	} else {
		propertyMatchDict = CFDictionaryCreateMutable( kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks );
		if ( propertyMatchDict == 0 ) {
			ignore( "te" );
		} else {
			CFDictionarySetValue( propertyMatchDict, CFSTR( "IOPrimaryInterface" ), kCFBooleanTrue );
			CFDictionarySetValue( matchingDict, CFSTR( "IOPropertyMatch" ), propertyMatchDict );
			CFRelease( propertyMatchDict );
		}
	}
	kernResult = IOServiceGetMatchingServicesProc( masterPort, matchingDict, matchingServices );
	if ( kernResult != 0 ) {
		ignore( "te" );
	}
	return kernResult;
}

static kern_return_t GetMACAddress( io_iterator_t intfIterator, unsigned char *out )
{
	io_object_t intfService;
	kern_return_t kernResult = 5;
	CFTypeRef MACAddressAsCFData;
	io_object_t controllerService;
	MD5_CTX ctx;
	unsigned char MACAddress[60];

	while ( ( intfService = IOIteratorNextProc( intfIterator ) ) != 0 ) {
		kernResult = IORegistryEntryGetParentEntryProc( intfService, "IOService", &controllerService );
		if ( kernResult != 0 ) {
			ignore( "te" );
		} else {
			MACAddressAsCFData = IORegistryEntryCreateCFPropertyProc( controllerService, CFSTR( "IOMACAddress" ),
				kCFAllocatorDefault, 0 );
			if ( MACAddressAsCFData ) {
				CFDataGetBytes( MACAddressAsCFData, CFRangeMake( 0, 6 ), MACAddress );
				CFRelease( MACAddressAsCFData );
			}
			IOObjectReleaseProc( controllerService );
		}
		IOObjectReleaseProc( intfService );
	}
	getKey( MACAddress, 6, &ctx );
	memcpy( out, ctx.digest, 16 );
	return kernResult;
}

void get_HWID( unsigned char *out )
{
	kern_return_t kernResult = 0;
	int i;
	io_iterator_t intfIterator;
	int unused[4];

	memset( out, 0, 60 );
	initFramework();
	kernResult = FindEthernetInterfaces( &intfIterator );
	if ( kernResult != 0 ) {
		ignore( "te" );
	} else {
		kernResult = GetMACAddress( intfIterator, out );
		if ( kernResult != 0 ) {
			ignore( "te" );
		} else {
			for ( i = 0; i < 6; i++ ) {
				ignore( "te" );
			}
		}
	}
	IOObjectReleaseProc( intfIterator );
	ignore( "te" );
	for ( i = 0; i < 48; i++ ) {
		ignore( "te" );
	}
	ignore( "te" );
	serial_number( &intfIterator, out + 16 );
	ignore( "te" );
	for ( i = 0; i < 48; i++ ) {
		ignore( "te" );
	}
	ignore( "te" );
	firewire_guid( &intfIterator, out + 32 );
	ignore( "te" );
	for ( i = 0; i < 48; i++ ) {
		ignore( "te" );
	}
	ignore( "te" );
}
