/*
 * SecuROM for Mac: declarations shared by the check module's files.
 * Our reconstruction; the original header is not available.
 */
#ifndef SECUROM_H
#define SECUROM_H

#include <string.h>
void bzero( void *s, size_t n );
#include <stdlib.h>
#include <stdio.h>

typedef unsigned char Boolean;
typedef short SInt16;
typedef unsigned short UInt16;
typedef const unsigned char *ConstStringPtr;
typedef void *ModalFilterUPP;
typedef short OSErr;
typedef long OSStatus;
typedef const struct __CFString *CFStringRef;
typedef struct __CFBundle *CFBundleRef;
typedef const struct __CFURL *CFURLRef;
typedef const struct __CFAllocator *CFAllocatorRef;
typedef const void *CFTypeRef;
typedef struct FSRef {
	unsigned char hidden[80];
} FSRef;

typedef unsigned long UInt32;
typedef unsigned long long UInt64;
typedef struct UnsignedWide {
	UInt32 lo;
	UInt32 hi;
} UnsignedWide;
typedef UnsignedWide AbsoluteTime;
typedef UnsignedWide Nanoseconds;
AbsoluteTime UpTime( void );
Nanoseconds AbsoluteToNanoseconds( AbsoluteTime absoluteTime );
int initClockFramework( void );
int clock_counter( UInt64 *counter );
float clock_ms( UInt64 start, UInt64 end, UInt64 freq );
typedef long CFIndex;
typedef struct CFRange {
	CFIndex location;
	CFIndex length;
} CFRange;
static __inline__ __attribute__( ( always_inline ) ) CFRange CFRangeMake( CFIndex loc, CFIndex len )
{
	CFRange range;
	range.location = loc;
	range.length = len;
	return range;
}
typedef const struct __CFData *CFDataRef;
typedef struct __CFDictionary *CFMutableDictionaryRef;
typedef const struct __CFDictionary *CFDictionaryRef;
typedef const struct __CFNumber *CFNumberRef;
typedef const struct __CFBoolean *CFBooleanRef;
typedef struct { int a[6]; } CFDictionaryKeyCallBacks;
typedef struct { int a[5]; } CFDictionaryValueCallBacks;
extern const CFDictionaryKeyCallBacks kCFTypeDictionaryKeyCallBacks;
extern const CFDictionaryValueCallBacks kCFTypeDictionaryValueCallBacks;
extern const CFBooleanRef kCFBooleanTrue;
CFMutableDictionaryRef CFDictionaryCreateMutable( CFAllocatorRef allocator, CFIndex capacity,
	const CFDictionaryKeyCallBacks *keyCallBacks, const CFDictionaryValueCallBacks *valueCallBacks );
void CFDictionarySetValue( CFMutableDictionaryRef theDict, const void *key, const void *value );
CFIndex CFDataGetLength( CFDataRef theData );
void CFDataGetBytes( CFDataRef theData, CFRange range, unsigned char *buffer );
Boolean CFNumberGetValue( CFNumberRef number, int theType, void *valuePtr );
void *CFBundleGetFunctionPointerForName( CFBundleRef bundle, CFStringRef functionName );
typedef CFTypeRef CFPropertyListRef;
extern const CFStringRef kCFPreferencesAnyApplication;
extern const CFStringRef kCFPreferencesCurrentUser;
extern const CFStringRef kCFPreferencesAnyHost;
CFStringRef CFStringCreateWithCString( CFAllocatorRef alloc, const char *cStr, unsigned long encoding );
CFDataRef CFDataCreate( CFAllocatorRef allocator, const unsigned char *bytes, CFIndex length );
CFPropertyListRef CFPreferencesCopyValue( CFStringRef key, CFStringRef applicationID, CFStringRef userName, CFStringRef hostName );
void CFPreferencesSetValue( CFStringRef key, CFPropertyListRef value, CFStringRef applicationID, CFStringRef userName, CFStringRef hostName );
Boolean CFPreferencesSynchronize( CFStringRef applicationID, CFStringRef userName, CFStringRef hostName );

typedef unsigned int mach_port_t;
typedef mach_port_t io_object_t;
typedef io_object_t io_iterator_t;
typedef io_object_t io_registry_entry_t;
typedef io_object_t io_service_t;
typedef int kern_return_t;
typedef char io_name_t[128];

/* CFByteOrder.h, 10.4 SDK */
static __inline__ __attribute__( ( always_inline ) ) UInt16 CFSwapInt16( UInt16 arg )
{
	__asm__( "xchgb %h0, %b0" : "+q"( arg ) );
	return arg;
}
static __inline__ __attribute__( ( always_inline ) ) UInt16 CFSwapInt16BigToHost( UInt16 arg )
{
	return CFSwapInt16( arg );
}
static __inline__ __attribute__( ( always_inline ) ) unsigned int CFSwapInt32LittleToHost( unsigned int arg )
{
	return arg;
}
const unsigned char *CFDataGetBytePtr( CFDataRef theData );
Boolean CFStringGetCString( CFStringRef theString, char *buffer, CFIndex bufferSize, unsigned long encoding );

/* one CD or DVD drive found through IOKit, see readX.c */
struct device {
	int type; /* 2 = CD (IOCDMedia), 1 = DVD (IODVDMedia) */
	int startBlock;
	unsigned int blockSize;
	char path[256];
	struct device *next;
};

/* RSA's MD5 (md5.c, 1990): the digest lives in the context */
typedef unsigned long UINT4;
typedef struct {
	UINT4 i[2];
	UINT4 buf[4];
	unsigned char in[64];
	unsigned char digest[16];
} MD5_CTX;
void MD5Init( MD5_CTX *mdContext );
void MD5Update( MD5_CTX *mdContext, unsigned char *inBuf, unsigned short inLen );
void MD5Final( MD5_CTX *mdContext );

CFStringRef enc2cfstrNew( const char *enc );

extern const CFAllocatorRef kCFAllocatorSystemDefault;
extern const CFAllocatorRef kCFAllocatorDefault;
OSErr FSFindFolder( short vRefNum, unsigned long folderType, Boolean createFolder, FSRef *foundRef );
CFURLRef CFURLCreateFromFSRef( CFAllocatorRef allocator, const FSRef *fsRef );
CFURLRef CFURLCreateCopyAppendingPathComponent( CFAllocatorRef allocator, CFURLRef url, CFStringRef pathComponent, Boolean isDirectory );
CFBundleRef CFBundleCreate( CFAllocatorRef allocator, CFURLRef bundleURL );
Boolean CFBundleLoadExecutable( CFBundleRef bundle );
void CFBundleUnloadExecutable( CFBundleRef bundle );
void CFRelease( CFTypeRef cf );
#define CFSTR( s ) ( (CFStringRef)__builtin___CFStringMakeConstantString( "" s "" ) )

#pragma options align=mac68k
typedef struct AlertStdAlertParamRec {
	Boolean movable;
	Boolean helpButton;
	ModalFilterUPP filterProc;
	ConstStringPtr defaultText;
	ConstStringPtr cancelText;
	ConstStringPtr otherText;
	SInt16 defaultButton;
	SInt16 cancelButton;
	UInt16 position;
} AlertStdAlertParamRec;
#pragma options align=reset

extern int StandardAlert( SInt16 alertType, ConstStringPtr error, ConstStringPtr explanation,
	const AlertStdAlertParamRec *param, SInt16 *outItemHit );

typedef struct KEY {
	unsigned int d[4];
} KEY;

/* the block the loader passes to do_main */
struct checkParams {
	int unknown0;
	int mode;
	int base;
	int projectID;
	unsigned char key_base[16];
	unsigned char checker_key[16];
};

/* the same block, as the hardware check reads it */
struct hwParams {
	int unknown0;
	int mode;
	unsigned char id[3][16];
};

/*
 * The bundle's global arrays carry no extra alignment: GCC's i386 rule that
 * aligns any aggregate of 32 bytes or more to 32 bytes (ix86_data_alignment)
 * was not applied to them, though it was to the static arrays. Every Apple
 * GCC we have applies it; an explicit alignment attribute is the only way
 * to keep it off, so the large globals are marked with their natural
 * alignment.
 */
#define SR_NATURAL_ALIGN( n ) __attribute__(( aligned( n ) ))

/* data */
/*
 * One measurement range and its gaps. Declared with 68K alignment (2 bytes):
 * that is what makes GCC fold the field offset into the address the way the
 * bundle's code does (expand_assignment's MEM_ALIGN test).
 */
#pragma options align=mac68k
typedef struct LSPMOD {
	unsigned int start;
	unsigned int end;
	unsigned int gap[8];
} LSPMOD;
#pragma options align=reset

extern unsigned char hwid[64];
extern unsigned char protectiontitle[8];
extern unsigned char protectiontext[0xb7];
extern unsigned char protectionbutton[9];
extern unsigned char hwprotectiontitle[0xc];
extern unsigned char hwprotectiontext[0x7c];
extern int base;
extern int projectID;

/* functions defined in other files */
int *loadPreferences( void );
int storePreferences( void );
void printBinData( int *data );
int initReadFramework( void );
int finalizeReadFramework( void );
Boolean initReadDevices( void );
Boolean closeDevice( void );
Boolean hasMoreReadDevices( void );
Boolean nextReadDevice( void );
int checkdisc( int *binData );
char *enc2strNew( unsigned char *enc );
char *enc2strNew_r( unsigned char *enc, char *out, int size );
char *pascal2cstring( unsigned char *s );
unsigned char *cstring2pascal( char *s );
void get_HWID( unsigned char *out );
Boolean CheckIfDVD( void );
int getStartBlock( void );
void getSector16( unsigned char *buf );
Boolean doRead( unsigned char *buf, int sector, int count );
/* the timing parameters CalcLspModif hands back (14 bytes, packed) */
#pragma pack( 1 )
struct lspParams {
	short gapStep;
	short gapStep2;
	short gapStep3;
	float jitter;
	float factor;
};
#pragma pack()

int CheckSector16SecurityAddOn( unsigned char *sector );
int GetDwordCheckSum( void *data, int size );
int GenerateHash( void *data, int len );
int CheckSecunda( Boolean b, int count, unsigned int *binData, char *flag );
float DecodeSecunda( unsigned int *binData, char *flag );

/* preferences, see prefs.c and prefsX.c */
int initPreferencesFrameworkX( CFBundleRef bundle );
char *loadPreferenceX( const char *name, int *size );
OSErr storePreferenceX( const char *name, char *data, int size );

/* the device layer (CD/DVD reading), see readX.c */
void initReadFrameworkX( CFBundleRef bundle );
Boolean initReadDevicesX( void );
Boolean hasMoreReadDevicesX( void );
Boolean nextReadDeviceX( void );
Boolean doReadX( unsigned char *buf, int sector, int count );
Boolean closeDeviceX( void );
void getSector16X( unsigned char *buf );
Boolean hasReadDeviceX( void );
int getStartBlockX( void );
Boolean nextReadDeviceXB( Boolean keep );
int CheckIfDVDX( void );
int getInterfaceX( void );
Boolean hasReadDevice( void );
int getInterface( void );

#endif
