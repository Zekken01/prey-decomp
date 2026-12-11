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
