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

// HUMANHEAD: no idLib here; the binary has no static initializer for this file

// HUMANHEAD: the Mac build's CD check, written from the Mac binary
#include <Carbon/Carbon.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOBSD.h>
#include <IOKit/storage/IOMedia.h>
#include <IOKit/storage/IOCDMedia.h>
#include <IOKit/storage/IODVDMedia.h>

// state shared by the "Insert CD" window and its handlers
typedef struct {
	unsigned char *	volumeName;
	short			vRefNum;
	WindowRef		window;
	bool			found;
} insertCD_t;

mach_port_t	gMasterPort;	// DECOMP: a common symbol in the binary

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
static OSStatus InsertCDHandler( EventHandlerCallRef handler, EventRef event, void *userData ) {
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
	Boolean isWhole = false;
	if ( IOObjectConformsTo( media, kIOMediaClass ) ) {
		CFTypeRef whole = IORegistryEntryCreateCFProperty( media, CFSTR( kIOMediaWholeKey ), kCFAllocatorDefault, 0 );
		if ( whole ) {
			isWhole = CFBooleanGetValue( (CFBooleanRef)whole );
			CFRelease( whole );
		}
	}
	if ( isWhole ) {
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
		isWhole = false;
	}
	return isWhole;
}

/*
==================
FindWholeOpticalMedia

Checks a device and everything above it in the IOKit tree.
==================
*/
static Boolean FindWholeOpticalMedia( io_object_t service ) {
	Boolean found = false;
	io_iterator_t parents;
	if ( IORegistryEntryCreateIterator( service, kIOServicePlane, kIORegistryIterateRecursively | kIORegistryIterateParents, &parents ) == KERN_SUCCESS && parents ) {
		IOObjectRetain( service );
		do {
			found = IsWholeOpticalMedia( service );
			IOObjectRelease( service );
		} while ( ( service = IOIteratorNext( parents ) ) && !found );
		IOObjectRelease( parents );
	}
	return found;
}

/*
==================
DeviceIsOpticalDisc

True if a BSD device is on CD or DVD media.
==================
*/
static Boolean DeviceIsOpticalDisc( const char *bsdName ) {
	Boolean found = false;
	CFMutableDictionaryRef matching = IOBSDNameMatching( gMasterPort, 0, bsdName );
	if ( matching ) {
		io_iterator_t services;
		if ( IOServiceGetMatchingServices( gMasterPort, matching, &services ) == KERN_SUCCESS && services ) {
			io_object_t service = IOIteratorNext( services );
			IOObjectRelease( services );
			if ( service ) {
				found = FindWholeOpticalMedia( service );
				IOObjectRelease( service );
			}
		}
	}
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

	if ( IOMasterPort( MACH_PORT_NULL, &gMasterPort ) != KERN_SUCCESS ) {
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
static void InsertCDEventTimer( EventLoopTimerRef timer, void *userData ) {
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
	EventLoopTimerRef timer;
	insertCD_t		insert = { volumeName, 0, NULL, false };
	IBNibRef		nib;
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
