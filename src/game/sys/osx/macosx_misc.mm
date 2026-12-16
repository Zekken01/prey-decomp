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

// HUMANHEAD: Carbon and the C++ library for the iTunes music library reader below
#include <Carbon/Carbon.h>
#include <iostream>
#include <string>
#include <vector>

void idSysLocal::OpenURL( const char *url, bool doexit ) {
	// HUMANHEAD: the Mac build only hands the URL to the workspace
	[[ NSWorkspace sharedWorkspace] openURL: [ NSURL URLWithString: 
		[ NSString stringWithCString: url ] ] ];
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

/*
===============================================================================

	HUMANHEAD: iTunes music library

	Written from the Mac binary. The jukebox plays the tracks of the user's
	iTunes playlist named "Prey", read from the iTunes library XML file.

===============================================================================
*/

// QuickTime's Movies.h is not in the SDK tree here
extern "C" OSErr EnterMovies( void );

/*
==================
GetMusicLibraryFile
==================
*/
static OSStatus GetMusicLibraryFile( FSRef *libraryRef ) {
	// HUMANHEAD: a local const array; GCC makes it static (kFolderTypePrecendence.206707)
	const OSType kFolderTypePrecendence[] = { kMusicDocumentsFolderType, kDocumentsFolderType };
	OSStatus err = noErr;
	Boolean found = false;

	if ( !libraryRef ) {
		return paramErr;
	}

	for ( int i = 0; i < 2; i++ ) {
		FSRef folderRef;
		err = FSFindFolder( kUserDomain, kFolderTypePrecendence[i], kDontCreateFolder, &folderRef );
		if ( err == noErr ) {
			CFURLRef folderURL = CFURLCreateFromFSRef( NULL, &folderRef );
			if ( folderURL ) {
				found = false;
				CFURLRef fileURL = CFURLCreateCopyAppendingPathComponent( NULL, folderURL, CFSTR( "iTunes/iTunes Music Library.xml" ), false );
				if ( fileURL ) {
					if ( CFURLGetFSRef( fileURL, libraryRef ) ) {
						Boolean isFolder = false;
						Boolean wasAliased = false;
						err = FSResolveAliasFile( libraryRef, true, &isFolder, &wasAliased );
						if ( err == noErr ) {
							found = true;
						}
					}
					CFRelease( fileURL );
				}
				CFRelease( folderURL );
				if ( found ) {
					break;
				}
			}
		}
	}
	if ( !found ) {
		err = '!XML';
	}
	return err;
}

/*
==================
CopyPlaylists
==================
*/
OSStatus CopyPlaylists( CFDictionaryRef library, CFArrayRef *playlists ) {
	if ( !library || !playlists ) {
		return paramErr;
	}
	*playlists = (CFArrayRef)CFDictionaryGetValue( library, CFSTR( "Playlists" ) );
	if ( !*playlists ) {
		return coreFoundationUnknownErr;
	}
	CFRetain( *playlists );
	return noErr;
}

/*
==================
CopyTracks
==================
*/
OSStatus CopyTracks( CFDictionaryRef library, CFDictionaryRef *tracks ) {
	if ( !library || !tracks ) {
		return paramErr;
	}
	*tracks = (CFDictionaryRef)CFDictionaryGetValue( library, CFSTR( "Tracks" ) );
	if ( !*tracks ) {
		return coreFoundationUnknownErr;
	}
	CFRetain( *tracks );
	return noErr;
}

/*
==================
CopyPlaylistWithName
==================
*/
OSStatus CopyPlaylistWithName( CFArrayRef playlists, CFStringRef name, CFDictionaryRef *playlist ) {
	if ( !playlists || !name || !playlist ) {
		return paramErr;
	}
	*playlist = NULL;

	CFIndex count = CFArrayGetCount( playlists );
	for ( CFIndex i = 0; i < count; i++ ) {
		CFDictionaryRef list = (CFDictionaryRef)CFArrayGetValueAtIndex( playlists, i );
		if ( !list ) {
			continue;
		}
		CFStringRef listName = (CFStringRef)CFDictionaryGetValue( list, CFSTR( "Name" ) );
		if ( !listName ) {
			continue;
		}
		if ( CFStringCompare( name, listName, 0 ) == kCFCompareEqualTo ) {
			*playlist = list;
			CFRetain( list );
			return noErr;
		}
	}
	return '!PyL';
}

/*
==================
CopyTrackURLsOfPlaylist
==================
*/
OSStatus CopyTrackURLsOfPlaylist( CFDictionaryRef playlist, CFDictionaryRef tracks, CFArrayRef *trackURLs ) {
	if ( !playlist || !tracks || !trackURLs ) {
		return paramErr;
	}
	*trackURLs = NULL;

	CFArrayRef items = (CFArrayRef)CFDictionaryGetValue( playlist, CFSTR( "Playlist Items" ) );
	if ( !items ) {
		return noErr;
	}

	CFIndex count = CFArrayGetCount( items );
	CFMutableArrayRef urls = CFArrayCreateMutable( NULL, count, &kCFTypeArrayCallBacks );
	if ( !urls ) {
		return coreFoundationUnknownErr;
	}

	for ( CFIndex i = 0; i < count; i++ ) {
		CFDictionaryRef item = (CFDictionaryRef)CFArrayGetValueAtIndex( items, i );
		if ( !item ) {
			continue;
		}
		CFNumberRef trackIDNumber = (CFNumberRef)CFDictionaryGetValue( item, CFSTR( "Track ID" ) );
		if ( !trackIDNumber ) {
			continue;
		}
		long trackID;
		if ( !CFNumberGetValue( trackIDNumber, kCFNumberLongType, &trackID ) ) {
			continue;
		}
		CFStringRef key = CFStringCreateWithFormat( NULL, NULL, CFSTR( "%d" ), trackID );
		if ( !key ) {
			continue;
		}
		CFDictionaryRef track = (CFDictionaryRef)CFDictionaryGetValue( tracks, key );
		CFRelease( key );
		if ( !track ) {
			continue;
		}
		CFStringRef location = (CFStringRef)CFDictionaryGetValue( track, CFSTR( "Location" ) );
		if ( !location ) {
			continue;
		}
		CFURLRef url = CFURLCreateWithString( NULL, location, NULL );
		if ( !url ) {
			continue;
		}
		CFArrayAppendValue( urls, url );
		CFRelease( url );
	}

	*trackURLs = CFArrayCreateCopy( NULL, urls );
	OSStatus err = *trackURLs ? noErr : coreFoundationUnknownErr;
	CFRelease( urls );
	return err;
}

/*
==================
CopyFileForkContents
==================
*/
OSStatus CopyFileForkContents( SInt16 forkRef, CFDataRef *contents ) {
	if ( !contents ) {
		return paramErr;
	}
	*contents = NULL;

	SInt64 size;
	OSStatus err = FSGetForkSize( forkRef, &size );
	if ( err != noErr ) {
		return err;
	}
	if ( size > 0x7FFFFFFF ) {
		return fileBoundsErr;
	}

	CFMutableDataRef data = CFDataCreateMutable( NULL, (CFIndex)size );
	if ( !data ) {
		return coreFoundationUnknownErr;
	}
	CFDataSetLength( data, (CFIndex)size );

	ByteCount actualCount;
	err = FSReadFork( forkRef, fsFromStart, 0, (ByteCount)size, CFDataGetMutableBytePtr( data ), &actualCount );
	if ( err == noErr ) {
		*contents = data;
	} else {
		CFRelease( data );
	}
	return err;
}

/*
==================
CopyDataForkContents
==================
*/
OSStatus CopyDataForkContents( const FSRef *fileRef, CFDataRef *contents ) {
	if ( !fileRef || !contents ) {
		return paramErr;
	}
	*contents = NULL;

	HFSUniStr255 forkName;
	OSStatus err = FSGetDataForkName( &forkName );
	if ( err != noErr ) {
		return err;
	}

	SInt16 forkRef;
	err = FSOpenFork( fileRef, forkName.length, forkName.unicode, fsRdPerm, &forkRef );
	if ( err != noErr ) {
		return err;
	}
	err = CopyFileForkContents( forkRef, contents );
	FSCloseFork( forkRef );
	return err;
}

/*
==================
CopyMusicLibrary
==================
*/
OSStatus CopyMusicLibrary( CFDictionaryRef *library ) {
	if ( !library ) {
		return paramErr;
	}
	*library = NULL;

	FSRef libraryRef;
	OSStatus err = GetMusicLibraryFile( &libraryRef );
	if ( err == noErr ) {
		CFDataRef data = NULL;
		err = CopyDataForkContents( &libraryRef, &data );
		if ( err == noErr ) {
			*library = (CFDictionaryRef)CFPropertyListCreateFromXMLData( NULL, data, kCFPropertyListImmutable, NULL );
		}
		if ( data ) {
			CFRelease( data );
		}
	}
	return err;
}

/*
==================
CopyTrackURLsOfNamedPlaylist
==================
*/
OSStatus CopyTrackURLsOfNamedPlaylist( CFStringRef name, CFArrayRef *trackURLs ) {
	if ( !name || !trackURLs ) {
		return paramErr;
	}
	*trackURLs = NULL;

	CFDictionaryRef library = NULL;
	CFArrayRef playlists = NULL;
	CFDictionaryRef tracks = NULL;
	CFDictionaryRef playlist = NULL;

	OSStatus err = CopyMusicLibrary( &library );
	if ( err == noErr ) {
		err = CopyPlaylists( library, &playlists );
	}
	if ( err == noErr ) {
		err = CopyTracks( library, &tracks );
	}
	if ( err == noErr ) {
		err = CopyPlaylistWithName( playlists, name, &playlist );
	}
	if ( err == noErr ) {
		err = CopyTrackURLsOfPlaylist( playlist, tracks, trackURLs );
	}

	if ( playlist ) {
		CFRelease( playlist );
	}
	if ( tracks ) {
		CFRelease( tracks );
	}
	if ( playlists ) {
		CFRelease( playlists );
	}
	if ( library ) {
		CFRelease( library );
	}
	return err;
}

/*
==================
OSX_GetiTunesMusic

The file system paths of the tracks in the "Prey" playlist, read once.
==================
*/
OSStatus OSX_GetiTunesMusic( std::vector<std::string> &music ) {
	static std::vector<std::string> sMusicString;
	static bool sRunOnce = false;
	static OSStatus sErr;

	if ( !sRunOnce ) {
		EnterMovies();
		sRunOnce = true;

		CFArrayRef urls = NULL;
		sErr = CopyTrackURLsOfNamedPlaylist( CFSTR( "Prey" ), &urls );
		if ( urls ) {
			if ( sErr == noErr ) {
				CFIndex count = CFArrayGetCount( urls );
				sMusicString.reserve( count );
				for ( CFIndex i = 0; i < count; i++ ) {
					CFURLRef url = (CFURLRef)CFArrayGetValueAtIndex( urls, i );
					if ( !url ) {
						continue;
					}
					char path[1024];
					if ( !CFURLGetFileSystemRepresentation( url, true, (UInt8 *)path, sizeof( path ) ) ) {
						continue;
					}
					sMusicString.push_back( std::string( path ) );
				}
			}
			CFRelease( urls );
		}
	}

	if ( sErr == noErr ) {
		music = sMusicString;
	}
	return sErr;
}
