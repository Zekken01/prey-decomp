/*
===========================================================================

Doom 3 GPL Source Code
Copyright (C) 1999-2011 id Software LLC, a ZeniMax Media company. 

This file is part of the Doom 3 GPL Source Code (?Doom 3 Source Code?).  

Doom 3 Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Doom 3 Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Doom 3 Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the Doom 3 Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the Doom 3 Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

#define GL_GLEXT_LEGACY // AppKit.h include pulls in gl.h already
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#include "../../idlib/precompiled.h"
#include "../sys_local.h"

// HUMANHEAD: the Mac build's CD check and call-stack stubs, written from the Mac binary
#include <Carbon/Carbon.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOBSD.h>
#include <IOKit/storage/IOMedia.h>
#include <IOKit/storage/IOCDMedia.h>
#include <IOKit/storage/IODVDMedia.h>

void Sys_ShutdownSymbols( void ) {
}

void Sys_GetCallStack( address_t *callStack, const int callStackSize ) {
	int i;
	for ( i = 0; i < callStackSize; i++ ) {
		callStack[i] = 0;
	}
}

const char *Sys_GetCallStackStr( const address_t *callStack, const int callStackSize ) {
	return "";
}

const char *Sys_GetCallStackCurStr( int depth ) {
	return "";
}

const char *Sys_GetCallStackCurAddressStr( int depth ) {
	return "";
}

void EditorPrintConsole( const char *text ) {
}

// state shared by the "Insert CD" window and its handlers
typedef struct {
	unsigned char *	volumeName;
	short			vRefNum;
	WindowRef		window;
	bool			found;
} insertCD_t;

static mach_port_t	cdMasterPort;

/*
==================
BringApplicationToFront
==================
*/
void BringApplicationToFront( void ) {
	ProcessSerialNumber	currentProcess;
	ProcessSerialNumber	frontProcess;
	EventRecord			event;
	Boolean				same;

	GetFrontProcess( &frontProcess );
	GetCurrentProcess( &currentProcess );
	for ( ;; ) {
		SameProcess( &currentProcess, &frontProcess, &same );
		if ( same ) {
			break;
		}
		SetFrontProcess( &currentProcess );
		WaitNextEvent( 0, &event, 0, NULL );
		GetFrontProcess( &frontProcess );
	}
}

/*
==================
InsertCDHandler

The window's "not now" button gives up waiting.
==================
*/
OSStatus InsertCDHandler( EventHandlerCallRef handler, EventRef event, void *userData ) {
	HICommand command;

	GetEventParameter( event, kEventParamDirectObject, typeHICommand, NULL, sizeof( command ), NULL, &command );
	if ( command.commandID != 'not!' ) {
		return eventNotHandledErr;
	}
	insertCD_t *insert = (insertCD_t *)userData;
	insert->found = false;
	QuitAppModalLoopForWindow( insert->window );
	return noErr;
}

/*
==================
LookForDisk

Finds a mounted volume by name.
==================
*/
bool LookForDisk( unsigned char *volumeName, short *vRefNum ) {
	Str32			name;
	HParamBlockRec	pb;
	OSErr			err;

	pb.volumeParam.ioCompletion = NULL;
	pb.volumeParam.ioVolIndex = 1;
	pb.volumeParam.ioVRefNum = 0;
	pb.volumeParam.ioNamePtr = name;
	do {
		err = PBHGetVInfoSync( &pb );
		if ( err == noErr && IdenticalString( name, volumeName, NULL ) == 0 ) {
			*vRefNum = pb.volumeParam.ioVRefNum;
			return true;
		}
		pb.volumeParam.ioVolIndex++;
	} while ( err != nsvErr );
	return false;
}

/*
==================
IsWholeOpticalMedia
==================
*/
static Boolean IsWholeOpticalMedia( io_object_t media ) {
	if ( !IOObjectConformsTo( media, kIOMediaClass ) ) {
		return false;
	}
	CFTypeRef whole = IORegistryEntryCreateCFProperty( media, CFSTR( kIOMediaWholeKey ), kCFAllocatorDefault, 0 );
	if ( !whole ) {
		return false;
	}
	Boolean isWhole = CFBooleanGetValue( (CFBooleanRef)whole );
	CFRelease( whole );
	if ( !isWhole ) {
		return false;
	}
	io_string_t path;
	IORegistryEntryGetPath( media, kIOServicePlane, path );
	if ( strstr( path, "disk image" ) ) {
		return false;
	}
	if ( IOObjectConformsTo( media, kIOCDMediaClass ) || IOObjectConformsTo( media, kIODVDMediaClass ) ) {
		return true;
	}
	io_name_t className;
	IOObjectGetClass( media, className );
	return false;
}

/*
==================
DeviceIsOpticalDisc

Walks up the IOKit tree from a BSD device looking for CD or DVD media.
==================
*/
static Boolean DeviceIsOpticalDisc( const char *bsdName ) {
	CFMutableDictionaryRef matching = IOBSDNameMatching( cdMasterPort, 0, bsdName );
	if ( !matching ) {
		return false;
	}
	io_iterator_t services;
	if ( IOServiceGetMatchingServices( cdMasterPort, matching, &services ) != KERN_SUCCESS || !services ) {
		return false;
	}
	io_object_t service = IOIteratorNext( services );
	IOObjectRelease( services );
	if ( !service ) {
		return false;
	}

	Boolean found = false;
	io_iterator_t parents;
	if ( IORegistryEntryCreateIterator( service, kIOServicePlane, kIORegistryIterateRecursively | kIORegistryIterateParents, &parents ) == KERN_SUCCESS && parents ) {
		IOObjectRetain( service );
		io_object_t media = service;
		do {
			found = IsWholeOpticalMedia( media );
			IOObjectRelease( media );
		} while ( ( media = IOIteratorNext( parents ) ) && !found );
		IOObjectRelease( parents );
	}
	IOObjectRelease( service );
	return found;
}

/*
==================
VerifyVolumeIsCD

True if the named volume is on a CD or DVD, not a disk image.
==================
*/
bool VerifyVolumeIsCD( unsigned char *volumeName ) {
	CFStringRef target = CFStringCreateWithPascalString( kCFAllocatorDefault, volumeName, kCFStringEncodingUTF8 );

	if ( IOMasterPort( MACH_PORT_NULL, &cdMasterPort ) != KERN_SUCCESS ) {
		return false;
	}

	FSVolumeInfo	info;
	HFSUniStr255	uniName;
	FSVolumeRefNum	volume;
	char			name[256];
	OSErr			err;
	ItemCount		volumeIndex = 1;

	do {
		memset( &info, 0, sizeof( info ) );
		err = FSGetVolumeInfo( kFSInvalidVolumeRefNum, volumeIndex, &volume, kFSVolInfoFSInfo, &info, &uniName, NULL );
		CFStringRef volName = CFStringCreateWithCharacters( kCFAllocatorDefault, uniName.unicode, uniName.length );
		if ( !CFStringGetCString( volName, name, sizeof( name ), kCFStringEncodingUTF8 ) ) {
			name[0] = 0;
		}
		if ( err == noErr && CFStringCompare( target, volName, 0 ) == kCFCompareEqualTo ) {
			HParamBlockRec			pb;
			GetVolParmsInfoBuffer	parms;

			pb.ioParam.ioNamePtr = NULL;
			pb.ioParam.ioVRefNum = volume;
			pb.ioParam.ioBuffer = (Ptr)&parms;
			pb.ioParam.ioReqCount = sizeof( parms );
			err = PBHGetVolParmsSync( &pb );
			if ( err == noErr ) {
				return DeviceIsOpticalDisc( (const char *)parms.vMDeviceID );
			}
		}
		volumeIndex++;
	} while ( err != nsvErr );

	return false;
}

/*
==================
InsertCDEventTimer

Polls for the disc while the "Insert CD" window is up.
==================
*/
void InsertCDEventTimer( EventLoopTimerRef timer, void *userData ) {
	insertCD_t *insert = (insertCD_t *)userData;

	if ( insert->found ) {
		insert->found = true;
	} else if ( LookForDisk( insert->volumeName, &insert->vRefNum ) ) {
		insert->found = true;
		QuitAppModalLoopForWindow( insert->window );
	}
}

/*
==================
AskForDisk

Shows the "Insert CD" window until the named volume appears or the
player gives up.
==================
*/
bool AskForDisk( unsigned char *volumeName, short *vRefNum ) {
	insertCD_t		insert = { volumeName, 0, NULL, false };
	IBNibRef		nib;
	EventLoopTimerRef timer;
	EventTypeSpec	commandEvent;

	CreateNibReferenceWithCFBundle( CFBundleGetMainBundle(), CFSTR( "ASLCore" ), &nib );
	if ( CreateWindowFromNib( nib, CFSTR( "Insert CD" ), &insert.window ) != noErr ) {
		return false;
	}

	commandEvent.eventClass = kEventClassCommand;
	commandEvent.eventKind = kEventCommandProcess;
	EventHandlerUPP handler = NewEventHandlerUPP( InsertCDHandler );
	InstallEventHandler( GetWindowEventTarget( insert.window ), handler, 1, &commandEvent, &insert, NULL );
	EventLoopTimerUPP timerProc = NewEventLoopTimerUPP( InsertCDEventTimer );
	InstallEventLoopTimer( GetCurrentEventLoop(), 0, 0.25, timerProc, &insert, &timer );

	RepositionWindow( insert.window, NULL, kWindowAlertPositionOnMainScreen );
	ShowWindow( insert.window );
	RunAppModalLoopForWindow( insert.window );

	DisposeWindow( insert.window );
	DisposeEventHandlerUPP( handler );
	RemoveEventLoopTimer( timer );
	DisposeEventLoopTimerUPP( timerProc );

	if ( insert.found ) {
		BringApplicationToFront();
	}
	if ( insert.found ) {
		*vRefNum = insert.vRefNum;
	}
	return insert.found;
}
// HUMANHEAD END

/*
==================
idSysLocal::OpenURL
==================
*/
void idSysLocal::OpenURL( const char *url, bool doexit ) {
	static bool	quit_spamguard = false;

	if ( quit_spamguard ) {
		common->DPrintf( "Sys_OpenURL: already in a doexit sequence, ignoring %s\n", url );
		return;
	}

	common->Printf("Open URL: %s\n", url);

	
	[[ NSWorkspace sharedWorkspace] openURL: [ NSURL URLWithString: 
		[ NSString stringWithCString: url ] ] ];

	if ( doexit ) {
		quit_spamguard = true;
		cmdSystem->BufferCommandText( CMD_EXEC_APPEND, "quit\n" );
	}
}

/*
==================
Sys_DoStartProcess
==================
*/
void Sys_DoStartProcess( const char *exeName, bool dofork = true ) {
	common->Printf( "TODO: Sys_DoStartProcess %s\n", exeName );
}

/*
==================
OSX_GetLocalizedString
==================
*/
const char* OSX_GetLocalizedString( const char* key )
{
	NSString *string = [ [ NSBundle mainBundle ] localizedStringForKey:[ NSString stringWithCString: key ]
													 value:@"No translation" table:nil];
	return [string cString];
}

/*
=================
Sys_DLL_Load

HUMANHEAD: the Mac loads the game as a CFBundle. Written from the Mac binary.
=================
*/
int Sys_DLL_Load( const char *path ) {
	char		bundlePath[256];
	CFBundleRef	bundle = NULL;

	strcpy( bundlePath, path );
	// load the bundle, not the executable inside it
	char *ext = strnstr( bundlePath, ".bundle/", sizeof( bundlePath ) );
	if ( ext ) {
		ext[7] = '\0';
	}
	CFStringRef bundleString = CFStringCreateWithCString( NULL, bundlePath, kCFStringEncodingUTF8 );
	if ( bundleString ) {
		CFURLRef bundleURL = CFURLCreateWithFileSystemPath( NULL, bundleString, kCFURLPOSIXPathStyle, true );
		if ( bundleURL ) {
			bundle = CFBundleCreate( kCFAllocatorDefault, bundleURL );
			CFRelease( bundleURL );
			CFRelease( bundleString );
			if ( bundle ) {
				if ( CFBundleLoadExecutable( bundle ) ) {
					return (int)bundle;
				}
				CFRelease( bundle );
				bundle = NULL;
			}
		}
	}
	Sys_Printf( "CFBundleCreate '%s' failed\n", path );
	return (int)bundle;
}

/*
=================
Sys_DLL_GetProcAddress
=================
*/
void* Sys_DLL_GetProcAddress( int handle, const char *sym ) {
	CFStringRef symString = CFStringCreateWithCString( NULL, sym, kCFStringEncodingMacRoman );
	void *ret = CFBundleGetFunctionPointerForName( (CFBundleRef)handle, symString );
	if ( !ret ) {
		Sys_Printf( "CFBundleGetFunctionPointerForName '%s' failed\n", sym );
	}
	if ( symString ) {
		CFRelease( symString );
	}
	return ret;
}

/*
=================
Sys_DLL_Unload

Unloading a bundle is only safe from Mac OS X 10.4 on.
=================
*/
void Sys_DLL_Unload( int handle ) {
	long version;
	OSErr err = Gestalt( gestaltSystemVersion, &version );
	if ( handle && err == noErr && version >= 0x1040 ) {
		CFBundleUnloadExecutable( (CFBundleRef)handle );
		CFRelease( (CFBundleRef)handle );
	}
}
