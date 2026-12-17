/*
 * SecuROM for Mac: the device layer. Finds the CD and DVD drives through
 * IOKit and reads sectors from their raw BSD devices (/dev/rdiskN).
 * Decompiled from the __OINK bundle; names from its symbol table.
 * The device class names and "/dev/" are stored encoded (see enc2strNew).
 */
#include "securom.h"

#define ENC_DEV "\x05\x00\x00\x00\x4b\x01\x13\x59\x2f"
#define ENC_IOCDMEDIA "\x09\x00\x00\x00\x06\x0c\x07\x09\x28\x01\x0d\x08\x61"
#define ENC_IODVDMEDIA "\x0a\x00\x00\x00\x06\x0b\x12\x12\x09\x28\x01\x0d\x08\x61"

int ( *openProc )( const char *path, int flags, ... );
long long ( *lseekProc )( int fd, long long offset, int whence );
long ( *readProc )( int fd, void *buf, unsigned long nbytes );
int ( *closeProc )( int fd );
kern_return_t ( *IOObjectReleaseProc )( io_object_t object );
CFTypeRef ( *IORegistryEntryCreateCFPropertyProc )( io_registry_entry_t entry, CFStringRef key,
	CFAllocatorRef allocator, unsigned int options );
io_object_t ( *IOIteratorNextProc )( io_iterator_t iterator );
kern_return_t ( *IOServiceGetMatchingServicesProc )( mach_port_t masterPort, CFDictionaryRef matching,
	io_iterator_t *existing );
CFMutableDictionaryRef ( *IOServiceMatchingProc )( const char *name );
kern_return_t ( *IOMasterPortProc )( mach_port_t bootstrapPort, mach_port_t *masterPort );

struct device *devices;
int fd = -1;

/* IOCDTypes.h */
typedef struct {
	unsigned char minute;
	unsigned char second;
	unsigned char frame;
} CDMSF;
typedef struct {
	unsigned char session;
	unsigned char control_adr;
	unsigned char tno;
	unsigned char point;
	CDMSF address;
	unsigned char zero;
	CDMSF p;
} CDTOCDescriptor;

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

void initReadFrameworkX( CFBundleRef bundle )
{
	OSErr err;
	Boolean loaded;
	CFBundleRef iokitBundle = 0;

	openProc = CFBundleGetFunctionPointerForName( bundle, CFSTR( "open" ) );
	if ( !openProc ) {
		ignore( "te" );
		exit( 1 );
	}
	lseekProc = CFBundleGetFunctionPointerForName( bundle, CFSTR( "lseek" ) );
	if ( !lseekProc ) {
		ignore( "te" );
		exit( 1 );
	}
	readProc = CFBundleGetFunctionPointerForName( bundle, CFSTR( "read" ) );
	if ( !readProc ) {
		ignore( "te" );
		exit( 1 );
	}
	closeProc = CFBundleGetFunctionPointerForName( bundle, CFSTR( "close" ) );
	if ( !closeProc ) {
		ignore( "te" );
		exit( 1 );
	}
	err = CreateFrameworkBundleFromName( CFSTR( "IOKit.framework" ), &iokitBundle );
	if ( err == 0 && iokitBundle ) {
		loaded = CFBundleLoadExecutable( iokitBundle );
		if ( loaded ) {
			IOObjectReleaseProc = CFBundleGetFunctionPointerForName( iokitBundle, CFSTR( "IOObjectRelease" ) );
			if ( !IOObjectReleaseProc ) {
				ignore( "te" );
				exit( 1 );
			}
			IORegistryEntryCreateCFPropertyProc = CFBundleGetFunctionPointerForName( iokitBundle, CFSTR( "IORegistryEntryCreateCFProperty" ) );
			if ( !IORegistryEntryCreateCFPropertyProc ) {
				ignore( "te" );
				exit( 1 );
			}
			IOIteratorNextProc = CFBundleGetFunctionPointerForName( iokitBundle, CFSTR( "IOIteratorNext" ) );
			if ( !IOIteratorNextProc ) {
				ignore( "te" );
				exit( 1 );
			}
			IOServiceGetMatchingServicesProc = CFBundleGetFunctionPointerForName( iokitBundle, CFSTR( "IOServiceGetMatchingServices" ) );
			if ( !IOServiceGetMatchingServicesProc ) {
				ignore( "te" );
				exit( 1 );
			}
			IOServiceMatchingProc = CFBundleGetFunctionPointerForName( iokitBundle, CFSTR( "IOServiceMatching" ) );
			if ( !IOServiceMatchingProc ) {
				ignore( "te" );
				exit( 1 );
			}
			IOMasterPortProc = CFBundleGetFunctionPointerForName( iokitBundle, CFSTR( "IOMasterPort" ) );
			if ( !IOMasterPortProc ) {
				ignore( "te" );
				exit( 1 );
			}
		}
	}
}

Boolean doReadX( unsigned char *buf, int sector, int count )
{
	if ( devices == 0 ) {
		return 0;
	}
	if ( fd < 0 ) {
		fd = openProc( devices->path, 0, 0 );
		ignore( "te" );
		if ( fd == -1 ) {
			ignore( "te" );
			return 0;
		}
		ignore( "te" );
	}
	if ( lseekProc( fd, sector * devices->blockSize, 0 ) == -1 ) {
		ignore( "te" );
		return 0;
	}
	if ( readProc( fd, buf, devices->blockSize ) != devices->blockSize ) {
		ignore( "te" );
		return 0;
	}
	return 1;
}

Boolean closeDeviceX( void )
{
	if ( devices == 0 ) {
		return 0;
	}
	if ( fd >= 0 ) {
		closeProc( fd );
	}
	fd = -1;
	return 1;
}

static int getBlockSizeX( io_object_t media )
{
	CFNumberRef number;
	int size;

	number = IORegistryEntryCreateCFPropertyProc( media, CFSTR( "Preferred Block Size" ), kCFAllocatorDefault, 0 );
	CFNumberGetValue( number, 9, &size );
	return size;
}

/* the start of the last session: the highest lead-out (point 0xB0) in the TOC */
static unsigned int readTocX( io_object_t media )
{
	const unsigned char *bytes;
	int i;
	const UInt16 *toc;
	const CDTOCDescriptor *desc;
	CFDataRef data;
	unsigned int maxBlock = 0;
	unsigned int block;

	data = IORegistryEntryCreateCFPropertyProc( media, CFSTR( "TOC" ), kCFAllocatorDefault, 0 );
	bytes = CFDataGetBytePtr( data );
	toc = (const UInt16 *)bytes;
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	desc = (const CDTOCDescriptor *)( bytes + 4 );
	for ( i = 0; i < CFSwapInt16BigToHost( *toc ) - 2; i += sizeof( CDTOCDescriptor ) ) {
		if ( desc->point == 0xb0 ) {
			block = 0;
			block += desc->address.minute;
			block *= 60;
			block += desc->address.second;
			block *= 75;
			block += desc->address.frame;
			if ( block > maxBlock ) {
				maxBlock = block;
			}
		}
		ignore( "te" );
		ignore( "te" );
		ignore( "te" );
		ignore( "te" );
		ignore( "te" );
		ignore( "te" );
		ignore( "te" );
		ignore( "te" );
		desc++;
	}
	ignore( "te" );
	return maxBlock;
}

static kern_return_t FindEjectableCDMedia( io_iterator_t *mediaIterator, const char *mediaClass )
{
	kern_return_t kernResult;
	CFMutableDictionaryRef classesToMatch;
	mach_port_t masterPort;

	kernResult = IOMasterPortProc( 0, &masterPort );
	if ( kernResult != 0 ) {
		ignore( "te" );
	}
	classesToMatch = IOServiceMatchingProc( mediaClass );
	if ( classesToMatch == 0 ) {
		ignore( "te" );
	} else {
		CFDictionarySetValue( classesToMatch, CFSTR( "Ejectable" ), kCFBooleanTrue );
	}
	kernResult = IOServiceGetMatchingServicesProc( masterPort, classesToMatch, mediaIterator );
	if ( kernResult != 0 ) {
		ignore( "te" );
	}
	return kernResult;
}

static kern_return_t GetBSDPath( io_object_t media, struct device *dev, CFIndex maxPathSize )
{
	kern_return_t kernResult = 5;
	CFTypeRef bsdPathAsCFString;

	dev->path[0] = 0;
	if ( media ) {
		bsdPathAsCFString = IORegistryEntryCreateCFPropertyProc( media, CFSTR( "BSD Name" ), kCFAllocatorDefault, 0x61 );
		if ( bsdPathAsCFString ) {
			size_t devPathLength;

			strcpy( dev->path, enc2strNew( ENC_DEV ) );
			strcat( dev->path, "r" );
			devPathLength = strlen( dev->path );
			if ( CFStringGetCString( bsdPathAsCFString, dev->path + devPathLength, maxPathSize - devPathLength, 0x600 ) ) {
				ignore( "te" );
				kernResult = 0;
			}
			CFRelease( bsdPathAsCFString );
		}
	}
	return kernResult;
}

static void buildPaths( io_iterator_t mediaIterator, int type )
{
	kern_return_t kernResult;
	io_object_t nextMedia;
	struct device *dev;

	nextMedia = IOIteratorNextProc( mediaIterator );
	while ( nextMedia ) {
		dev = malloc( sizeof( struct device ) );
		dev->type = type;
		kernResult = GetBSDPath( nextMedia, dev, 256 );
		if ( type == 2 ) {
			ignore( "te" );
			dev->startBlock = readTocX( nextMedia );
		} else {
			ignore( "te" );
			dev->startBlock = 0;
		}
		dev->blockSize = getBlockSizeX( nextMedia );
		if ( dev->path != 0 ) {
			dev->next = devices;
			devices = dev;
		}
		IOObjectReleaseProc( nextMedia );
		nextMedia = IOIteratorNextProc( mediaIterator );
	}
}

static Boolean nextReadDeviceXB( Boolean keep )
{
	if ( keep == 0 ) {
		ignore( "te" );
		closeDeviceX();
		if ( devices ) {
			devices = devices->next;
		}
	}
	fd = -1;
	return devices != 0;
}

Boolean initReadDevicesX( void )
{
	kern_return_t kernResult;
	io_iterator_t mediaIterator;

	devices = 0;
	fd = -1;
	kernResult = FindEjectableCDMedia( &mediaIterator, enc2strNew( ENC_IOCDMEDIA ) );
	buildPaths( mediaIterator, 2 );
	kernResult = FindEjectableCDMedia( &mediaIterator, enc2strNew( ENC_IODVDMEDIA ) );
	buildPaths( mediaIterator, 1 );
	return 1;
}

Boolean hasReadDeviceX( void )
{
	return devices != 0;
}

Boolean hasMoreReadDevicesX( void )
{
	return devices && devices->next;
}

Boolean nextReadDeviceX( void )
{
	closeDeviceX();
	return nextReadDeviceXB( 0 );
}

void getSector16X( unsigned char *buf )
{
	unsigned char *sector;
	unsigned char *data;

	if ( devices ) {
		sector = malloc( devices->blockSize );
		doReadX( sector, devices->startBlock + 16, 1 );
		if ( devices->type == 2 ) {
			if ( sector[15] == 2 ) {
				data = sector + 24;
			} else {
				data = sector + 16;
			}
		} else {
			data = sector;
		}
		memcpy( buf, data, 0x800 );
		free( sector );
	}
}

int getStartBlockX( void )
{
	if ( devices ) {
		return devices->startBlock;
	}
	return 0;
}

int getInterfaceX( void )
{
	return 5;
}

int CheckIfDVDX( void )
{
	if ( devices ) {
		return devices->type == 1;
	}
	return 0;
}
