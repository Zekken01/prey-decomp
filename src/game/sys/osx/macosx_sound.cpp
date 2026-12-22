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

#include "../../idlib/precompiled.h"
#include "../../sound/snd_local.h"

#include <Carbon/Carbon.h>
#include <CoreAudio/CoreAudio.h>
#include <QuickTime/Movies.h>	// HUMANHEAD: iTunes jukebox playback
#include <vector>
#include <string>

idCVar s_device( "s_device", "-1", CVAR_SYSTEM | CVAR_ARCHIVE | CVAR_INTEGER, "Sound device to use. -1 for default device" );

class idAudioHardwareOSX : public idAudioHardware {
public:
	idAudioHardwareOSX();
    ~idAudioHardwareOSX();

    bool	Initialize( );

	// OSX driver doesn't support memory map API
	bool	Lock( void **pDSLockedBuffer, ulong *dwDSLockedBufferSize ) { return false; }
	bool	Unlock( void *pDSLockedBuffer, dword dwDSLockedBufferSize ) { return false; }
	bool	GetCurrentPosition( ulong *pdwCurrentWriteCursor ) { return false; }
	int		GetMixBufferSize( void )  { return 0; }
	
	int		GetNumberOfSpeakers( void );

	// OSX driver doesn't support write API
	bool	Flush( void ) { return false; }
	void	Write( bool ) { }
	short*	GetMixBuffer( void ) { return NULL; }
	
private:
	AudioDeviceID		selectedDevice;
	bool				activeIOProc;

	// HUMANHEAD: devices whose largest frame size is under MIXBUFFER_SAMPLES
	// get a whole mix rendered here and handed out a piece per callback
	// (names UNVERIFIED; offsets 0xc, 0x800c, 0x8010 from the Mac binary)
	typedef struct {
		float			samples[ MIXBUFFER_SAMPLES * 2 ];
		UInt32			framesLeft;
	} bufferedMix_t;

	bufferedMix_t		bufferedMix;
	bool				useBufferedIO;

	void				Reset( void );
	void				InitFailed( void );
	const char*			ExtractStatus( OSStatus status );
	void				GetAvailableNominalSampleRates( void );

	// AudioDevicePropertyListenerProc
	static OSStatus		DeviceListener(	AudioDeviceID			inDevice,
	   									UInt32					inChannel,
										Boolean					isInput,
										AudioDevicePropertyID	inPropertyID,
										void*					inClientData );

	// AudioDeviceIOProc
	static OSStatus		DeviceIOProc( AudioDeviceID				inDevice,
									  const AudioTimeStamp*		inNow,
									  const AudioBufferList*	inInputData,
									  const AudioTimeStamp*		inInputTime,
									  AudioBufferList*			outOutputData, 
									  const AudioTimeStamp*		inOutputTime,
									  void*						inClientData );

	// HUMANHEAD: AudioDeviceIOProc for small device buffers
	static OSStatus		DeviceBufferedIOProc( AudioDeviceID				inDevice,
											  const AudioTimeStamp*		inNow,
											  const AudioBufferList*	inInputData,
											  const AudioTimeStamp*		inInputTime,
											  AudioBufferList*			outOutputData, 
											  const AudioTimeStamp*		inOutputTime,
											  void*						inClientData );
};

/*
==========
iAudioHardware::Alloc
==========
*/
idAudioHardware *idAudioHardware::Alloc() { return new idAudioHardwareOSX; }

/*
==========
nextSmallerPow2

HUMANHEAD: largest power of two not above n
==========
*/
unsigned long nextSmallerPow2( unsigned long n ) {
	unsigned long pow2 = 0x80000000;
	while ( pow2 > n ) {
		pow2 >>= 1;
	}
	return pow2;
}

/*
==========
OSX_ReverseStereoChannels

HUMANHEAD: swaps the left and right channels, for s_reverse
==========
*/
void OSX_ReverseStereoChannels( AudioBufferList *bufferList ) {
	float *frame = (float*)bufferList->mBuffers[ 0 ].mData;
	UInt32 numFrames = bufferList->mBuffers[ 0 ].mDataByteSize / ( 2 * sizeof( float ) );
	for ( int i = 0; i < numFrames; i++ ) {
		float left = frame[ i * 2 ];
		frame[ i * 2 ] = frame[ i * 2 + 1 ];
		frame[ i * 2 + 1 ] = left;
	}
}

/*
==========
idAudioHardware::~idAudioHardware
==========
*/
idAudioHardware::~idAudioHardware() { }

/*
==========
idAudioHardwareOSX::idAudioHardwareOSX
==========
*/
idAudioHardwareOSX::idAudioHardwareOSX() {
	selectedDevice = kAudioDeviceUnknown;
	activeIOProc = false;
}

/*
==========
idAudioHardwareOSX::~idAudioHardwareOSX
==========
*/
idAudioHardwareOSX::~idAudioHardwareOSX() {
	Reset();
}

/*
==========
idAudioHardwareOSX::Reset
==========
*/
void idAudioHardwareOSX::Reset() {
	OSStatus status;

	if ( activeIOProc ) {
		if ( !useBufferedIO ) {
			status = AudioDeviceStop( selectedDevice, DeviceIOProc );
		} else {
			status = AudioDeviceStop( selectedDevice, DeviceBufferedIOProc );
		}
		if ( status != kAudioHardwareNoError ) {
			common->Warning( "idAudioHardwareOSX::Reset: AudioDeviceStop failed. status: %s", ExtractStatus( status ) );
		}
		if ( !useBufferedIO ) {
			status = AudioDeviceRemoveIOProc( selectedDevice, DeviceIOProc );
		} else {
			status = AudioDeviceRemoveIOProc( selectedDevice, DeviceBufferedIOProc );
		}
		if ( status != kAudioHardwareNoError ) {
			common->Warning( "idAudioHardwareOSX::Reset: AudioDeviceRemoveIOProc failed. status %s\n", ExtractStatus( status ) );
		}
		activeIOProc = false;
	}
	bufferedMix.framesLeft = 0;
	selectedDevice = kAudioDeviceUnknown;
	AudioHardwareUnload();
}

/*
=================
idAudioHardwareOSX::InitFailed
=================	
*/	
void idAudioHardwareOSX::InitFailed() {
	Reset();
	cvarSystem->SetCVarBool( "s_noSound", true );
	common->Warning( "sound subsystem disabled" );
	common->Printf( "------------------------------------------------\n" );
}

/*
==========
idAudioHardwareOSX::DeviceIOProc
==========
*/
OSStatus idAudioHardwareOSX::DeviceIOProc( AudioDeviceID			inDevice,
										   const AudioTimeStamp*	inNow,
										   const AudioBufferList*	inInputData,
										   const AudioTimeStamp*	inInputTime,
										   AudioBufferList*			outOutputData, 
										   const AudioTimeStamp*	inOutputTime,
										   void*					inClientData ) {

	// setup similar to async thread
	Sys_EnterCriticalSection();
	soundSystem->AsyncMix( (int)inOutputTime->mSampleTime, (float*)outOutputData->mBuffers[ 0 ].mData );
	Sys_LeaveCriticalSection();

	// doom mixes sound to -32768.0f 32768.0f range, scale down to -1.0f 1.0f
	SIMDProcessor->Mul( (Float32*)outOutputData->mBuffers[ 0 ].mData, 1.0f / 32768.0f, (Float32*)outOutputData->mBuffers[ 0 ].mData, MIXBUFFER_SAMPLES * 2 );

	// HUMANHEAD: s_reverse swaps the left and right channels
	if ( idSoundSystemLocal::s_reverse.GetInteger() ) {
		OSX_ReverseStereoChannels( outOutputData );
	}

	return kAudioHardwareNoError;
}

/*
==========
idAudioHardwareOSX::DeviceBufferedIOProc

HUMANHEAD: mixes a whole MIXBUFFER_SAMPLES block into the hardware object's
own buffer and copies it out across as many callbacks as it takes
==========
*/
OSStatus idAudioHardwareOSX::DeviceBufferedIOProc( AudioDeviceID			inDevice,
												   const AudioTimeStamp*	inNow,
												   const AudioBufferList*	inInputData,
												   const AudioTimeStamp*	inInputTime,
												   AudioBufferList*			outOutputData, 
												   const AudioTimeStamp*	inOutputTime,
												   void*					inClientData ) {
	bufferedMix_t *mix = (bufferedMix_t*)inClientData;
	if ( !mix ) {
		return kAudioHardwareBadObjectError;
	}

	UInt32 framesLeft = mix->framesLeft;
	UInt32 framesWanted = outOutputData->mBuffers[ 0 ].mDataByteSize / ( 2 * sizeof( float ) );

	UInt32 newFramesLeft;
	if ( framesLeft < framesWanted ) {
		if ( framesLeft ) {
			memcpy( outOutputData->mBuffers[ 0 ].mData, &mix->samples[ ( MIXBUFFER_SAMPLES - framesLeft ) * 2 ], framesLeft * 2 * sizeof( float ) );
			framesWanted -= framesLeft;
		}

		// setup similar to async thread
		Sys_EnterCriticalSection();
		soundSystem->AsyncMix( (int)inOutputTime->mSampleTime, mix->samples );
		Sys_LeaveCriticalSection();

		// doom mixes sound to -32768.0f 32768.0f range, scale down to -1.0f 1.0f
		SIMDProcessor->Mul( mix->samples, 1.0f / 32768.0f, mix->samples, MIXBUFFER_SAMPLES * 2 );

		memcpy( (Byte*)outOutputData->mBuffers[ 0 ].mData + (int)framesLeft * 8, mix->samples, framesWanted * 2 * sizeof( float ) );
		newFramesLeft = MIXBUFFER_SAMPLES - framesWanted;
	} else {
		memcpy( outOutputData->mBuffers[ 0 ].mData, &mix->samples[ ( MIXBUFFER_SAMPLES - framesLeft ) * 2 ], framesWanted * 2 * sizeof( float ) );
		newFramesLeft = framesLeft - framesWanted;
	}
	mix->framesLeft = newFramesLeft;

	// s_reverse swaps the left and right channels
	if ( idSoundSystemLocal::s_reverse.GetInteger() ) {
		OSX_ReverseStereoChannels( outOutputData );
	}

	return kAudioHardwareNoError;
}

/*
==========
idAudioHardwareOSX::ExtractStatus
==========
*/
const char*	idAudioHardwareOSX::ExtractStatus( OSStatus status ) {
	static char buf[ sizeof( OSStatus ) + 1 ];
	strncpy( buf, (const char *)&status, sizeof( OSStatus ) );
	buf[ sizeof( OSStatus ) ] = '\0';
	return buf;
}


/*
==========
idAudioHardwareOSX::DeviceListener
==========
*/
OSStatus idAudioHardwareOSX::DeviceListener(	AudioDeviceID			inDevice,
												UInt32					inChannel,
												Boolean					isInput,
												AudioDevicePropertyID	inPropertyID,
												void*					inClientData) {
	common->Printf( "DeviceListener\n" );
	return kAudioHardwareNoError;
}

/*
==========
idAudioHardwareOSX::Initialize
==========
*/
bool idAudioHardwareOSX::Initialize( ) {

	UInt32			size;
	OSStatus		status;
	int				i, deviceCount;
	AudioDeviceID	*deviceList;
	char			buf[ 1024 ];

	status = AudioHardwareGetPropertyInfo( kAudioHardwarePropertyDevices, &size, NULL );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioHardwareGetPropertyInfo kAudioHardwarePropertyDevices failed. status: %s", ExtractStatus( status ) );
		InitFailed();
		return false;
	}

	deviceCount = size / sizeof( AudioDeviceID );
	if ( !deviceCount ) {
		common->Printf( "No sound device found\n" );
		InitFailed();
		return false;
	}

	deviceList = (AudioDeviceID*)malloc( size );
	status = AudioHardwareGetProperty( kAudioHardwarePropertyDevices, &size, deviceList );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioHardwareGetProperty kAudioHardwarePropertyDevices failed. status: %s", ExtractStatus( status ) );
		free( deviceList );
		InitFailed();
		return false;
	}

	common->Printf( "%d sound device(s)\n", deviceCount );
	for( i = 0; i < deviceCount; i++ ) {
		size = 1024;
		status = AudioDeviceGetProperty( deviceList[ i ], 0, false, kAudioDevicePropertyDeviceName, &size, buf );
		if ( status != kAudioHardwareNoError ) {
			common->Warning( "AudioDeviceGetProperty kAudioDevicePropertyDeviceName %d failed. status: %s", i, ExtractStatus( status ) );
			free( deviceList );
			InitFailed();
			return false;
		}
		common->Printf( "  %d: ID %d, %s - ", i, deviceList[ i ], buf );
		size = 1024;
		status = AudioDeviceGetProperty( deviceList[ i ], 0, false, kAudioDevicePropertyDeviceManufacturer, &size, buf );
		if ( status != kAudioHardwareNoError ) {
			common->Warning( "AudioDeviceGetProperty kAudioDevicePropertyDeviceManufacturer %d failed. status: %s", i, ExtractStatus( status ) );
			free( deviceList );
			InitFailed();
			return false;
		}
		common->Printf( "%s\n", buf );
	}

	if ( s_device.GetInteger() != -1 && s_device.GetInteger() < deviceCount ) {
		selectedDevice = deviceList[ s_device.GetInteger() ];
		common->Printf( "s_device: device ID %d\n", selectedDevice );
	} else {
		size = sizeof( selectedDevice );
		status = AudioHardwareGetProperty( kAudioHardwarePropertyDefaultOutputDevice, &size, &selectedDevice );
		if ( status != kAudioHardwareNoError ) {
			common->Warning( "AudioHardwareGetProperty kAudioHardwarePropertyDefaultOutputDevice failed. status: %s", ExtractStatus( status ) );

			free( deviceList );
			InitFailed();
			return false;
		}
		common->Printf( "select default device, ID %d\n", selectedDevice );
	}

	free( deviceList );
	deviceList = NULL;

	/*
	// setup a listener to watch for changes to properties
	status = AudioDeviceAddPropertyListener( selectedDevice, 0, false, kAudioDeviceProcessorOverload, DeviceListener, this );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceAddPropertyListener kAudioDeviceProcessorOverload failed. status: %s", ExtractStatus( status ) );
		InitFailed();
		return;
	}
	*/

	Float64 sampleRate;
	size = sizeof( sampleRate );
	status = AudioDeviceGetProperty( selectedDevice, 0, false, kAudioDevicePropertyNominalSampleRate, &size, &sampleRate );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceGetProperty %d kAudioDevicePropertyNominalSampleRate failed. status: %s", selectedDevice, ExtractStatus( status ) );
		InitFailed();
		return false;
	}
	common->Printf( "current nominal rate: %g\n", sampleRate );

	if ( sampleRate != PRIMARYFREQ ) {

		GetAvailableNominalSampleRates();

		sampleRate = PRIMARYFREQ;
		common->Printf( "setting rate to: %g\n", sampleRate );		
		status = AudioDeviceSetProperty( selectedDevice, NULL, 0, false, kAudioDevicePropertyNominalSampleRate, size, &sampleRate );
		if ( status != kAudioHardwareNoError ) {
			common->Warning( "AudioDeviceSetProperty %d kAudioDevicePropertyNominalSampleRate %g failed. status: %s", selectedDevice, sampleRate, ExtractStatus( status ) );
			InitFailed();
			return false;
		}
	}

	UInt32 frameSize;
	size = sizeof( UInt32 );
	status = AudioDeviceGetProperty( selectedDevice, 0, false, kAudioDevicePropertyBufferFrameSize, &size, &frameSize );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceGetProperty %d kAudioDevicePropertyBufferFrameSize failed.status: %s", selectedDevice, ExtractStatus( status ) );
		InitFailed();
		return false;
	}
	common->Printf( "current frame size: %d\n", frameSize );

	// get the allowed frame size range
	AudioValueRange frameSizeRange;
	size = sizeof( AudioValueRange );
	status = AudioDeviceGetProperty( selectedDevice, 0, false, kAudioDevicePropertyBufferFrameSizeRange, &size, &frameSizeRange );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceGetProperty %d kAudioDevicePropertyBufferFrameSizeRange failed. status: %s", selectedDevice, ExtractStatus( status ) );
		InitFailed();
		return false;
	}
	common->Printf( "frame size allowed range: %g %g\n", frameSizeRange.mMinimum, frameSizeRange.mMaximum );

	// HUMANHEAD: devices that can't take a whole mix per callback get the
	// largest power of two frame size they allow, fed from bufferedMix
	if ( frameSizeRange.mMaximum < MIXBUFFER_SAMPLES ) {
		useBufferedIO = true;
		bufferedMix.framesLeft = 0;
	} else {
		useBufferedIO = false;
	}

	if ( !useBufferedIO ) {
		if ( frameSize != (unsigned int)MIXBUFFER_SAMPLES ) {
			frameSize = MIXBUFFER_SAMPLES;
			common->Printf( "setting frame size to: %d\n", frameSize );
			size = sizeof( frameSize );
			status = AudioDeviceSetProperty( selectedDevice, NULL, 0, false, kAudioDevicePropertyBufferFrameSize, size, &frameSize );
			if ( status != kAudioHardwareNoError ) {
				common->Warning( "AudioDeviceSetProperty %d kAudioDevicePropertyBufferFrameSize failed. status: %s", selectedDevice, ExtractStatus( status ) );
				InitFailed();
				return false;
			}
		}
	} else {
		UInt32 bufferedFrameSize = nextSmallerPow2( (UInt32)frameSizeRange.mMaximum );
		if ( frameSize != bufferedFrameSize ) {
			frameSize = bufferedFrameSize;
			common->Printf( "setting frame size to: %d\n", frameSize );
			size = sizeof( frameSize );
			status = AudioDeviceSetProperty( selectedDevice, NULL, 0, false, kAudioDevicePropertyBufferFrameSize, size, &frameSize );
			if ( status != kAudioHardwareNoError ) {
				common->Warning( "AudioDeviceSetProperty %d kAudioDevicePropertyBufferFrameSize failed. status: %s", selectedDevice, ExtractStatus( status ) );
				InitFailed();
				return false;
			}
		}
	}

	if ( idSoundSystemLocal::s_numberOfSpeakers.GetInteger() != 2 ) {
		common->Warning( "only stereo sound currently supported" );
		idSoundSystemLocal::s_numberOfSpeakers.SetInteger( 2 );
	}
	UInt32 channels[ 2 ];
	size = 2 * sizeof( UInt32 );
	status = AudioDeviceGetProperty( selectedDevice, 0, false, 	kAudioDevicePropertyPreferredChannelsForStereo, &size, &channels );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceGetProperty %d kAudioDevicePropertyPreferredChannelsForStereo failed. status: %s", selectedDevice, ExtractStatus( status ) );
		InitFailed();
		return false;
	}
	common->Printf( "using stereo channel IDs %d %d\n", channels[ 0 ], channels[ 1 ] );

	if ( !useBufferedIO ) {
		status = AudioDeviceAddIOProc( selectedDevice, DeviceIOProc, NULL );
	} else {
		status = AudioDeviceAddIOProc( selectedDevice, DeviceBufferedIOProc, &bufferedMix );
	}
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceAddIOProc failed. status: %s", ExtractStatus( status ) );
		InitFailed();
		return false;
	}
	activeIOProc = true;

	if ( !useBufferedIO ) {
		status = AudioDeviceStart( selectedDevice, DeviceIOProc );
	} else {
		status = AudioDeviceStart( selectedDevice, DeviceBufferedIOProc );
	}
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceStart failed. status: %s", ExtractStatus( status ) );
		InitFailed();
		return false;
	}

	/*
	// allocate the mix buffer
	// it has the space for ROOM_SLICES_IN_BUFFER DeviceIOProc loops
	mixBufferSize =  dwSpeakers * dwSampleSize * dwPrimaryBitRate * ROOM_SLICES_IN_BUFFER / 8;
	mixBuffer = malloc( mixBufferSize );
	memset( mixBuffer, 0, mixBufferSize );
	*/

	return true;
}

/*
==========
idAudioHardwareOSX::GetAvailableNominalSampleRates
==========
*/
void idAudioHardwareOSX::GetAvailableNominalSampleRates( void ) {
	UInt32				size;
	OSStatus			status;
	int			   		i, rangeCount;
	AudioValueRange		*rangeArray;

	status = AudioDeviceGetPropertyInfo( selectedDevice, 0, false, kAudioDevicePropertyAvailableNominalSampleRates, &size, NULL );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceGetPropertyInfo %d kAudioDevicePropertyAvailableNominalSampleRates failed. status: %s", selectedDevice, ExtractStatus( status ) );
		return;
	}
	rangeCount = size / sizeof( AudioValueRange );
	rangeArray = (AudioValueRange *)malloc( size );

	common->Printf( "%d possible rate(s)\n", rangeCount );

	status = AudioDeviceGetProperty( selectedDevice, 0, false, kAudioDevicePropertyAvailableNominalSampleRates, &size, rangeArray );
	if ( status != kAudioHardwareNoError ) {
		common->Warning( "AudioDeviceGetProperty %d kAudioDevicePropertyAvailableNominalSampleRates failed. status: %s", selectedDevice, ExtractStatus( status ) );
		free( rangeArray );
		return;
	}

	for( i = 0; i < rangeCount; i++ ) {
		common->Printf( "  %d: min %g max %g\n", i, rangeArray[ i ].mMinimum, rangeArray[ i ].mMaximum );
	}

	free( rangeArray );
}

/*
==========
idAudioHardwareOSX::GetNumberOfSpeakers
==========
*/
int	idAudioHardwareOSX::GetNumberOfSpeakers() {
	return 2;	// HUMANHEAD: stereo only
}

/*
 ===============
 Sys_LoadOpenAL
 ===============
 */
// HUMANHEAD: the iTunes jukebox. Tracks from the "Prey" iTunes play list
// play through QuickTime; a control thread sets the movie volume from the
// player's distance to the jukebox speakers and samples its amplitude.
// Written from the Mac binary.
void OSX_GetiTunesMusic( std::vector<std::string> &list );

typedef struct {
	Movie *				movie;
	idList<idVec3>		speakers;
} iTunesThreadData_t;

Movie					mMovie = NULL;
bool						iTunesHasRun = false;
float					iTunesJukeboxVolume = 1.0f;
bool						iTunesThreadIsRunning = false;	// HUMANHEAD: not static in the binary

std::vector<std::string> iTunesMusicStringList;	// DECOMP: common symbols in the binary
xthreadInfo				iTunesThread;
bool						iTunesIsPaused;
bool						iTunesReleaseMovie;
float					iTunesCurrentAmplitude;
iTunesThreadData_t		iTunesThreadData;

/*
===============
OSX_StopiTunesControlThread
===============
*/
void OSX_StopiTunesControlThread( void ) {
	if ( iTunesHasRun && iTunesThreadIsRunning && iTunesThread.threadHandle ) {
		Sys_EnterCriticalSection();
		iTunesReleaseMovie = true;
		Sys_LeaveCriticalSection();
		Sys_WaitForEvent( TRIGGER_EVENT_THREE );
		iTunesThread.name = NULL;
		iTunesThread.threadHandle = 0;
		iTunesThread.threadId = 0;
	}
}

/*
===============
OSX_PauseiTunesTrack
===============
*/
void OSX_PauseiTunesTrack( void ) {
	if ( mMovie && !iTunesIsPaused ) {
		StopMovie( mMovie );
	}
	iTunesIsPaused = true;
}

/*
===============
OSX_UnPauseiTunesTrack
===============
*/
void OSX_UnPauseiTunesTrack( void ) {
	if ( mMovie && iTunesIsPaused ) {
		StartMovie( mMovie );
	}
	iTunesIsPaused = false;
}

/*
===============
OSX_GetCurrentAmplitude
===============
*/
float OSX_GetCurrentAmplitude( void ) {
	return iTunesCurrentAmplitude;
}

/*
===============
OSX_SetiTunesJukeboxVolume
===============
*/
void OSX_SetiTunesJukeboxVolume( float volume ) {
	iTunesJukeboxVolume = volume;
}

bool Sys_LoadOpenAL( void ) {
	OSX_GetiTunesMusic( iTunesMusicStringList );
	int numSongs = iTunesMusicStringList.size();
	common->Printf( "%d songs in the Prey iTunes play list\n", numSongs );

	long gestaltOSVersion;
	Gestalt( gestaltSystemVersion, &gestaltOSVersion );
	return gestaltOSVersion > 0x1039;	// HUMANHEAD: OpenAL works from 10.3.9 on
}

/*
===============
OSX_GetNumiTunesTracks
===============
*/
int OSX_GetNumiTunesTracks( void ) {
	return iTunesMusicStringList.size();
}

/*
===============
iTunesAmplitudeExtractor

Reads the samples QuickTime is playing, to drive the jukebox visuals.
Without QuickTime 7, or when the track can't be read, it makes up a
random amplitude instead.
===============
*/
class iTunesAmplitudeExtractor {
public:
	iTunesAmplitudeExtractor( Movie *movie ) : err( noErr ), session( NULL ), movie( movie ), useRandom( false ), layout( NULL ), layoutSize( 0 ) {
		long version;
		if ( Gestalt( gestaltQuickTime, &version ) != noErr || version > 0x07000000 ) {
		err = MovieAudioExtractionBegin( *movie, 0, &session );
		if ( err == noErr ) {
			err = MovieAudioExtractionGetPropertyInfo( session, kQTPropertyClass_MovieAudioExtraction_Audio, kQTMovieAudioExtractionAudioPropertyID_AudioChannelLayout, NULL, &layoutSize, NULL );
			if ( err == noErr ) {
				layout = ( AudioChannelLayout * )calloc( 1, layoutSize );
				if ( layout ) {
					err = MovieAudioExtractionGetProperty( session, kQTPropertyClass_MovieAudioExtraction_Audio, kQTMovieAudioExtractionAudioPropertyID_AudioChannelLayout, layoutSize, layout, NULL );
					if ( err == noErr ) {
						err = MovieAudioExtractionGetProperty( session, kQTPropertyClass_MovieAudioExtraction_Audio, kQTMovieAudioExtractionAudioPropertyID_AudioStreamBasicDescription, sizeof( asbd ), &asbd, NULL );
						if ( err == noErr ) {
							// 16 bit signed integer samples
							asbd.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
							asbd.mBitsPerChannel = 16;
							asbd.mBytesPerFrame = asbd.mBytesPerPacket = asbd.mChannelsPerFrame * 2;
							err = MovieAudioExtractionSetProperty( session, kQTPropertyClass_MovieAudioExtraction_Audio, kQTMovieAudioExtractionAudioPropertyID_AudioStreamBasicDescription, sizeof( asbd ), &asbd );
							if ( err == noErr ) {
								bufferList = ( AudioBufferList * )calloc( 1, sizeof( AudioBufferList ) );
								bufferList->mNumberBuffers = 1;
								bufferList->mBuffers[0].mNumberChannels = asbd.mChannelsPerFrame;
								bufferList->mBuffers[0].mDataByteSize = asbd.mChannelsPerFrame * 2000;
								bufferList->mBuffers[0].mData = calloc( 1, bufferList->mBuffers[0].mDataByteSize );
								if ( bufferList == NULL ) {
									useRandom = true;
								}
								return;
							}
						}
					}
				}
			}
		} else {
			common->Printf( "Cannot begin extracting audio samples from the movie, probably DRM protected.\n" );
		}
		useRandom = true;
		} else {
			common->Printf( "Need Quicktime 7 or above to extract audio samples.\n" );
			useRandom = true;
		}
	}

	~iTunesAmplitudeExtractor() {
		if ( bufferList ) {
			free( bufferList->mBuffers[0].mData );
			free( bufferList );
		}
		if ( layout ) {
			free( layout );
		}
		MovieAudioExtractionEnd( session );
	}

	float GetAmplitude( void ) {
		float amplitude;
		if ( useRandom ) {
			amplitude = getRandomAmplitude();
		} else {
			GetMovieTime( *movie, &timeRecord );
			err = MovieAudioExtractionSetProperty( session, kQTPropertyClass_MovieAudioExtraction_Movie, kQTMovieAudioExtractionMoviePropertyID_CurrentTime, sizeof( timeRecord ), &timeRecord );
			if ( err != noErr ) {
				amplitude = 0.0f;
			} else {
				UInt32 numFrames = 1000;
				UInt32 flags = 0;
				err = MovieAudioExtractionFillBuffer( session, &numFrames, bufferList, &flags );
				if ( err == noErr ) {
					if ( flags & kQTMovieAudioExtractionComplete ) {
						useRandom = true;
						amplitude = 0.0f;
					} else {
						short *samples = ( short * )bufferList->mBuffers[0].mData;
						float sum = 0.0f;
						for ( UInt32 i = 0; i < numFrames; i++ ) {
							sum += ( short )abs( samples[i] );
						}
						amplitude = sum / numFrames * ( 4.0f / 32768.0f );
					}
				}
			}
		}
		return amplitude;
	}

	float getRandomAmplitude( void ) {
		static idRandom rnd;
		static float fakeSamples[10];
		static int lastSample = 0;

		fakeSamples[lastSample++] = rnd.RandomFloat();
		if ( lastSample >= 10 ) {
			lastSample = 0;
		}
		float zero = 0.0f;
		float sum = zero;
		int start = 0;
		for ( int i = start; i < 10; i++ ) {
			sum += fakeSamples[i];
		}
		return sum * 0.1;
	}

private:
	OSStatus					err;
	MovieAudioExtractionRef		session;
	AudioBufferList *			bufferList;
	Movie *						movie;
	bool						useRandom;
	AudioStreamBasicDescription	asbd;
	AudioChannelLayout *		layout;
	UInt32						layoutSize;
	TimeRecord					timeRecord;
};

/*
===============
OSX_iTunesControlThread
===============
*/
unsigned int OSX_iTunesControlThread( void *data ) {
	iTunesThreadData_t *threadData = ( iTunesThreadData_t * )data;

	Sys_EnterCriticalSection();
	iTunesThreadIsRunning = true;
	Sys_LeaveCriticalSection();
	iTunesReleaseMovie = false;

	iTunesAmplitudeExtractor extractor( threadData->movie );

	int numSpeakers = iTunesThreadData.speakers.Num();
	float speakerVolume = soundSystemLocal.dB2Scale( -10.0f );

	while ( threadData->movie && !IsMovieDone( *threadData->movie ) ) {
		idVec3 playerOrigin;
		Sys_EnterCriticalSection();
		gameEdit->PlayerGetOrigin( playerOrigin );
		Sys_LeaveCriticalSection();

		float movieVolume = 0.0f;
		if ( !idSoundSystemLocal::s_noSound.GetBool() ) {
			float volume = 0.0f;
			for ( int i = 0; i < numSpeakers; i++ ) {
				float dist = ( playerOrigin - threadData->speakers[i] ).LengthFast() * DOOM_TO_METERS;
				if ( dist >= 20.0f ) {
					volume += 0.0f;
				} else if ( dist > 4.0f ) {
					float scale = idMath::ClampFloat( 0.0f, 1.0f, ( dist - 4.0f ) * -0.0625f + 1.0f );
					if ( idSoundSystemLocal::s_quadraticFalloff.GetBool() ) {
						scale *= scale;
					}
					volume += scale * speakerVolume;
				} else {
					volume += speakerVolume;
				}
			}
			volume = idMath::ClampFloat( 0.0f, 1.0f, volume * iTunesJukeboxVolume );
			movieVolume = soundSystemLocal.dB2Scale( idSoundSystemLocal::s_volume.GetFloat() ) * volume * 255.0f;
		}
		SetMovieVolume( *threadData->movie, ( short )movieVolume );
		MoviesTask( *threadData->movie, 0 );

		Sys_EnterCriticalSection();
		iTunesCurrentAmplitude = extractor.GetAmplitude();
		bool release = iTunesReleaseMovie;
		Sys_LeaveCriticalSection();
		if ( release ) {
			Sys_TriggerEvent( TRIGGER_EVENT_THREE );
			break;
		}
		sleep( 0 );
	}

	Sys_EnterCriticalSection();
	g_thread_count--;
	iTunesThreadIsRunning = false;
	Sys_LeaveCriticalSection();
}

/*
===============
OSX_StopiTunesTrack
===============
*/
void OSX_StopiTunesTrack( void ) {
	if ( mMovie ) {
		OSX_StopiTunesControlThread();
		StopMovie( mMovie );
		DisposeMovie( mMovie );
		mMovie = NULL;
	}
}

/*
===============
OSX_PlayiTunesTrack
===============
*/
bool OSX_PlayiTunesTrack( int track, idList<idVec3> &speakers ) {
	static OSStatus sErr;

	if ( track > 13 ) {
		return false;
	}
	if ( session->IsMultiplayer() ) {
		return false;
	}

	Handle dataRef = NULL;
	OSType dataRefType;
	int numTracks = iTunesMusicStringList.size();

	if ( iTunesHasRun ) {
		OSX_StopiTunesTrack();
	} else {
		iTunesHasRun = true;
		memset( &iTunesThread, 0, sizeof( iTunesThread ) );
	}

	if ( numTracks == 0 || track > numTracks ) {
		return false;
	}

	const char *path = iTunesMusicStringList[track - 1].c_str();
	CFURLRef url = CFURLCreateFromFileSystemRepresentation( CFAllocatorGetDefault(), ( const UInt8 * )path, strlen( path ), false );
	if ( url ) {
		sErr = QTNewDataReferenceFromCFURL( url, 0, &dataRef, &dataRefType );
		sErr = NewMovieFromDataRef( &mMovie, newMovieDontInteractWithUser | newMovieDontAskUnresolvedDataRefs, NULL, dataRef, dataRefType );
		DisposeHandle( dataRef );
		if ( sErr != noErr ) {
			common->Printf( "Cannot play iTunes track %d, probably AAC protected.\n", track );
			return false;
		}

		iTunesIsPaused = false;
		StartMovie( mMovie );

		iTunesThreadData.movie = &mMovie;
		iTunesThreadData.speakers = speakers;
		Sys_CreateThread( OSX_iTunesControlThread, &iTunesThreadData, THREAD_NORMAL, iTunesThread, "iTunesController", g_threads, &g_thread_count );
		return true;
	}
	// DECOMP: the original has no return here; the caller gets whatever is in eax (0, from url)
}
