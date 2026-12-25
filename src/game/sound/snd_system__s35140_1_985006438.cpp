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

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "snd_local.h"

extern const GUID EAXPROPERTYID_EAX50_Source;	// HUMANHEAD
#include "../framework/Session_local.h"	// HUMANHEAD: sessLocal

// HUMANHEAD/MACPORT: cvar list recovered from the Mac binary's static initialiser, in its order
#ifdef ID_DEDICATED
idCVar idSoundSystemLocal::s_noSound( "s_noSound", "1", CVAR_BOOL | CVAR_SOUND | CVAR_ROM, "" );
#else
idCVar idSoundSystemLocal::s_noSound( "s_noSound", "0", CVAR_BOOL | CVAR_SOUND | CVAR_NOCHEAT, "" );
#endif
idCVar idSoundSystemLocal::s_quadraticFalloff( "s_quadraticFalloff", "1", CVAR_BOOL | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_drawSounds( "s_drawSounds", "0", CVAR_INTEGER | CVAR_SOUND, "", 0.0f, 2.0f, idCmdSystem::ArgCompletion_Integer<0,2> );
idCVar idSoundSystemLocal::s_showStartSound( "s_showStartSound", "0", CVAR_BOOL | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_useOcclusion( "s_useOcclusion", "1", CVAR_BOOL | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_maxSoundsPerShader( "s_maxSoundsPerShader", "0", CVAR_SOUND | CVAR_ARCHIVE, "", 0.0f, 10.0f, idCmdSystem::ArgCompletion_Integer<0,10> );
idCVar idSoundSystemLocal::s_showLevelMeter( "s_showLevelMeter", "0", CVAR_INTEGER | CVAR_SOUND, "", 0.0f, 2.0f, idCmdSystem::ArgCompletion_Integer<0,2> );
idCVar idSoundSystemLocal::s_constantAmplitude( "s_constantAmplitude", "-1", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_minVolume6( "s_minVolume6", "0", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_dotbias6( "s_dotbias6", "0.8", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_minVolume2( "s_minVolume2", "0.25", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_dotbias2( "s_dotbias2", "1.1", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_spatializationDecay( "s_spatializationDecay", "2", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "" );
idCVar idSoundSystemLocal::s_reverse( "s_reverse", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "" );
idCVar idSoundSystemLocal::s_meterTopTime( "s_meterTopTime", "2000", CVAR_INTEGER | CVAR_SOUND | CVAR_ARCHIVE, "" );
idCVar idSoundSystemLocal::s_volume( "s_volume_dB", "0", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume in dB" );
idCVar idSoundSystemLocal::s_playDefaultSound( "s_playDefaultSound", "1", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "play a beep for missing sounds" );
idCVar idSoundSystemLocal::s_subFraction( "s_subFraction", "0.5", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume to subwoofer in 5.1" );
idCVar idSoundSystemLocal::s_globalFraction( "s_globalFraction", "0.8", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "volume to all speakers when not spatialized" );
idCVar idSoundSystemLocal::s_doorDistanceAdd( "s_doorDistanceAdd", "150", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "reduce sound volume with this distance when going through a door" );
idCVar idSoundSystemLocal::s_singleEmitter( "s_singleEmitter", "0", CVAR_INTEGER | CVAR_SOUND, "mute all sounds but this emitter" );
idCVar idSoundSystemLocal::s_numberOfSpeakers( "s_numberOfSpeakers", "2", CVAR_SOUND | CVAR_ARCHIVE, "number of speakers" );
idCVar idSoundSystemLocal::s_force22kHz( "s_force22kHz", "0", CVAR_BOOL | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_clipVolumes( "s_clipVolumes", "1", CVAR_BOOL | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_realTimeDecoding( "s_realTimeDecoding", "1", CVAR_BOOL | CVAR_SOUND | CVAR_INIT, "" );
idCVar idSoundSystemLocal::s_slowAttenuate( "s_slowAttenuate", "1", CVAR_BOOL | CVAR_SOUND, "slowmo sounds attenuate over shorted distance" );
idCVar idSoundSystemLocal::s_enviroSuitCutoffFreq( "s_enviroSuitCutoffFreq", "2000", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_enviroSuitCutoffQ( "s_enviroSuitCutoffQ", "2", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_reverbTime( "s_reverbTime", "1000", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_reverbFeedback( "s_reverbFeedback", "0.333", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_enviroSuitVolumeScale( "s_enviroSuitVolumeScale", "0.9", CVAR_FLOAT | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_skipHelltimeFX( "s_skipHelltimeFX", "0", CVAR_BOOL | CVAR_SOUND, "" );
idCVar idSoundSystemLocal::s_showSoundsInWalls( "s_showSoundsInWalls", "0", CVAR_BOOL | CVAR_SOUND, "Show sounds that are placed outside the world" );
idCVar idSoundSystemLocal::s_debugshakes( "s_debugshakes", "0", CVAR_BOOL | CVAR_SOUND, "Show sounds contributing to shakes" );
idCVar idSoundSystemLocal::s_lowPassPortals( "s_lowPassPortals", "-1500", CVAR_INTEGER | CVAR_SOUND, "Portal low-pass frequency" );
idCVar idSoundSystemLocal::s_eaxtools( "s_eaxtools", "0", CVAR_BOOL, "Allows use of eax zone placement tools" );
idCVar idSoundSystemLocal::s_voiceDucking( "s_voiceDucking", "1", CVAR_BOOL | CVAR_SOUND, "Whether voice ducking is enabled" );
idCVar idSoundSystemLocal::s_voiceDuckVolume( "s_voiceDuckVolume", "-4.5", CVAR_FLOAT | CVAR_SOUND, "Volume, in dB, to lower non-voice during voice playback" );
idCVar idSoundSystemLocal::s_voiceDuckFadeTimeOut( "s_voiceDuckFadeTimeOut", "0.2", CVAR_FLOAT | CVAR_SOUND, "Fade out transition time" );
idCVar idSoundSystemLocal::s_voiceDuckFadeTimeIn( "s_voiceDuckFadeTimeIn", "0.5", CVAR_FLOAT | CVAR_SOUND, "Fade in transition time" );
idCVar idSoundSystemLocal::s_lowPassSpirit( "s_lowPassSpirit", "-3000", CVAR_INTEGER | CVAR_SOUND, "Spiritwalk low-pass frequency" );
idCVar idSoundSystemLocal::s_musicvolume( "s_musicVolume_dB", "0", CVAR_FLOAT | CVAR_SOUND | CVAR_ARCHIVE, "music volume in dB" );
#if ID_OPENAL
idCVar idSoundSystemLocal::s_libOpenAL( "s_libOpenAL", "openal32.dll", CVAR_SOUND | CVAR_ARCHIVE, "OpenAL DLL name/path" );
idCVar idSoundSystemLocal::s_useOpenAL( "s_useOpenAL", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "use OpenAL" );
idCVar idSoundSystemLocal::s_useEAXReverb( "s_useEAXReverb", "1", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "use EAX reverb" );
idCVar idSoundSystemLocal::s_useEAXOcclusion( "s_useEAXOcclusion", "1", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "use EAX occlusion" );
idCVar idSoundSystemLocal::s_muteEAXReverb( "s_muteEAXReverb", "0", CVAR_BOOL | CVAR_SOUND, "mute EAX reverb" );
idCVar idSoundSystemLocal::s_decompressionLimit( "s_decompressionLimit", "1", CVAR_INTEGER | CVAR_SOUND | CVAR_ARCHIVE, "specifies maximum uncompressed sample length in seconds" );
#else
idCVar idSoundSystemLocal::s_libOpenAL( "s_libOpenAL", "openal32.dll", CVAR_SOUND | CVAR_ARCHIVE, "OpenAL is not supported in this build" );
idCVar idSoundSystemLocal::s_useOpenAL( "s_useOpenAL", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ROM, "OpenAL is not supported in this build" );
idCVar idSoundSystemLocal::s_useEAXOcclusion( "s_useEAXOcclusion", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "use EAX occlusion" );
idCVar idSoundSystemLocal::s_useEAXReverb( "s_useEAXReverb", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ROM, "EAX not available in this build" );
idCVar idSoundSystemLocal::s_muteEAXReverb( "s_muteEAXReverb", "0", CVAR_BOOL | CVAR_SOUND | CVAR_ROM, "mute eax reverb" );
idCVar idSoundSystemLocal::s_decompressionLimit( "s_decompressionLimit", "1", CVAR_INTEGER | CVAR_SOUND | CVAR_ROM, "specifies maximum uncompressed sample length in seconds" );
#endif
idCVar idSoundSystemLocal::s_loadOpenALFailed( "s_loadOpenALFailed", "0", CVAR_BOOL | CVAR_SOUND, "set to true if the OpenAL dll failed to load" );
idCVar idSoundSystemLocal::s_deviceName( "s_deviceName", "", CVAR_SOUND | CVAR_INIT | CVAR_ARCHIVE, "OpenAL device name" );
idCVar idSoundSystemLocal::s_minStereo( "s_minStereo", "8", CVAR_INTEGER | CVAR_SOUND | CVAR_ARCHIVE, "minimum number of stereo sounds" );
idCVar idSoundSystemLocal::s_useDeferredSettings( "s_useDeferredSettings", "1", CVAR_BOOL | CVAR_SOUND | CVAR_ARCHIVE, "use OpenAL deferred settings" );

bool idSoundSystemLocal::useOpenAL = false;
bool idSoundSystemLocal::useEAXReverb = false;
bool idSoundSystemLocal::useEAXOcclusion = false;	// HUMANHEAD: unused, but defined in the Mac binary
int idSoundSystemLocal::EAXAvailable = -1;
char idSoundSystemLocal::defaultDeviceName[128] = "";
char idSoundSystemLocal::deviceName[8][128] = { "" };	// HUMANHEAD

idSoundSystemLocal	soundSystemLocal;

/*
===============
ListSounds_f

Optional parameter to only list sounds containing that string
===============
*/
void ListSounds_f( const idCmdArgs &args ) {
	int _u0 = 0;
	int _u1 = 0;
	int _u2 = 0;
	int _u3 = 0;
	int _u4 = 0;
	int _u5 = 0;
	int _u6 = 0;
	int totalMemory = 0;
	const char	*snd = args.Argv( 1 );
	int i;

	if ( !soundSystemLocal.soundCache ) {
		common->Printf( "No sound.\n" );
		return;
	}

	int	totalSounds = 0;
	int totalSamples = 0;
	int totalOggMemory = 0;		// HUMANHEAD
	int totalPCMMemory = 0;
	totalMemory = 0;
	int totalOpenALMemory = 0;	// HUMANHEAD
	for( i = 0; i < soundSystemLocal.soundCache->GetNumObjects(); i++ ) {
		const idSoundSample *sample = soundSystemLocal.soundCache->GetObject(i);
		if ( !sample ) {
			continue;
		}
		if ( snd && sample->name.Find( snd, false ) < 0 ) {
			continue;
		}

		const waveformatex_t &info = sample->objectInfo;

		const char *stereo;
		stereo = ( info.nChannels == 2 ? "ST" : "  " );
		const char *format = ( info.wFormatTag == WAVE_FORMAT_TAG_OGG ) ? "OGG" : "WAV";
		const char *defaulted;
		defaulted = ( sample->defaultSound ? "(DEFAULTED)" : sample->purged ? "(PURGED)" : "" );

		common->Printf( "%s %dkHz %6dms %5dkB %4s %s%s\n", stereo, sample->objectInfo.nSamplesPerSec / 1000,
					soundSystemLocal.SamplesToMilliseconds( sample->LengthIn44kHzSamples() ),
					sample->objectMemSize >> 10, format, sample->name.c_str(), defaulted );

		// HUMANHEAD: memory split by format and by where it lives
		if ( !sample->purged ) {
			totalSamples += sample->objectSize;
			if ( sample->nonCacheData ) {
				if ( info.wFormatTag == WAVE_FORMAT_TAG_OGG ) {
					totalOggMemory += sample->objectMemSize;
				}
				if ( info.wFormatTag == WAVE_FORMAT_TAG_PCM ) {
					totalPCMMemory += sample->objectMemSize;
				}
				if ( sample->hardwareBuffer ) {
					totalOpenALMemory += sample->objectSize * 2;
				}
				if ( !sample->hardwareBuffer ) {
					totalMemory += sample->objectMemSize;
				}
			}
			if ( sample->hardwareBuffer ) {
				totalOpenALMemory += sample->objectMemSize;
			}
		}
		totalSounds++;
	}
	common->Printf( "%8d total sounds\n", totalSounds );
	common->Printf( "%8d total samples loaded\n", totalSamples );
	common->Printf( "%8d kB OGG samples loaded\n", totalOggMemory >> 10 );
	common->Printf( "%8d kB PCM samples loaded\n", totalPCMMemory >> 10 );
	common->Printf( "%8d kB total system memory used\n", totalMemory >> 10 );
	common->Printf( "%8d kB total openal memory used\n", totalOpenALMemory >> 10 );
#if ID_OPENAL
	common->Printf( "%8d kB total onboard memory used\n", ( alGetInteger( alGetEnumValue( (ALubyte*)"AL_EAX_RAM_SIZE" ) ) - alGetInteger( alGetEnumValue( (ALubyte*)"AL_EAX_RAM_FREE" ) ) ) >> 10 );
#endif
		// HUMANHEAD END
}

/*
===============
ListSoundDecoders_f
===============
*/
void ListSoundDecoders_f( const idCmdArgs &args ) {
	idSoundWorldLocal *sw = 0;
	int i, j, numActiveDecoders, numWaitingDecoders;

	sw = soundSystemLocal.currentSoundWorld;
	numActiveDecoders = numWaitingDecoders = 0;

	for ( i = 0; i < sw->emitters.Num(); i++ ) {
		idSoundEmitterLocal *sound = sw->emitters[i];

		if ( !sound ) {
			continue;
		}

		// run through all the channels
		for ( j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
			idSoundChannel	*chan = &sound->channels[j];

			if ( chan->decoder == NULL ) {
				continue;
			}

			idSoundSample *sample = chan->decoder->GetSample();

			if ( sample != NULL ) {
				continue;
			}

			const char *format = ( chan->leadinSample->objectInfo.wFormatTag == WAVE_FORMAT_TAG_OGG ) ? "OGG" : "WAV";
			common->Printf( "%3d waiting %s: %s\n", numWaitingDecoders, format, chan->leadinSample->name.c_str() );

			numWaitingDecoders++;
		}
	}

	for ( i = 0; i < sw->emitters.Num(); i++ ) {
		idSoundEmitterLocal *sound = sw->emitters[i];

		if ( !sound ) {
			continue;
		}

		// run through all the channels
		for ( j = 0; j < SOUND_MAX_CHANNELS; j++ ) {
			idSoundChannel	*chan = &sound->channels[j];

			if ( chan->decoder == NULL ) {
				continue;
			}

			idSoundSample *sample = chan->decoder->GetSample();

			if ( sample == NULL ) {
				continue;
			}

			const char *format = ( sample->objectInfo.wFormatTag == WAVE_FORMAT_TAG_OGG ) ? "OGG" : "WAV";

			int localTime = soundSystemLocal.GetCurrent44kHzTime() - chan->trigger44kHzTime;
			int sampleTime = sample->LengthIn44kHzSamples() * sample->objectInfo.nChannels;
			int percent;
			if ( localTime > sampleTime ) {
				if ( chan->parms.soundShaderFlags & SSF_LOOPING ) {
					percent = ( localTime % sampleTime ) * 100 / sampleTime;
				} else {
					percent = 100;
				}
			} else {
				percent = localTime * 100 / sampleTime;
			}

			common->Printf( "%3d decoding %3d%% %s: %s\n", numActiveDecoders, percent, format, sample->name.c_str() );

			numActiveDecoders++;
		}
	}

	common->Printf( "%d decoders\n", numWaitingDecoders + numActiveDecoders );
	common->Printf( "%d waiting decoders\n", numWaitingDecoders );
	common->Printf( "%d active decoders\n", numActiveDecoders );
	common->Printf( "%d kB decoder memory in %d blocks\n", idSampleDecoder::GetUsedBlockMemory() >> 10, idSampleDecoder::GetNumUsedBlocks() );
}

/*
===============
TestSound_f

  this is called from the main thread
===============
*/
void TestSound_f( const idCmdArgs &args ) {
	if ( args.Argc() != 2 ) {
		common->Printf( "Usage: testSound <file>\n" );
		return;
	}
	if ( soundSystemLocal.currentSoundWorld ) {
		soundSystemLocal.currentSoundWorld->PlayShaderDirectly( args.Argv( 1 ) );
	}
}

/*
===============
SoundReloadSounds_f

  this is called from the main thread
===============
*/
static void SoundReloadSounds_f( const idCmdArgs &args ) {
	if ( !soundSystemLocal.soundCache ) {
		return;
	}
	bool force = false;
	if ( args.Argc() == 2 ) {
		force = true;
	}
	soundSystem->SetMute( true );
	soundSystemLocal.soundCache->ReloadSounds( force );
	soundSystem->SetMute( false );
	common->Printf( "sound: changed sounds reloaded\n" );
}

/*
===============
SoundSystemRestart_f

restart the sound thread

  this is called from the main thread
===============
*/
void SoundSystemRestart_f( const idCmdArgs &args ) {
	soundSystem->SetMute( true );
	soundSystemLocal.ShutdownHW();
	soundSystemLocal.InitHW();
	soundSystemLocal.soundCache->ReloadSounds( true );	// HUMANHEAD
	soundSystem->SetMute( false );
}

/*
===============
idSoundSystemLocal::Init

initialize the sound system
===============
*/
void idSoundSystemLocal::Init() {

	common->Printf( "----- Initializing Sound System ------\n" );

	isInitialized = false;
	muted = false;
	shutdown = false;

	currentSoundWorld = NULL;
	soundCache = NULL;

	olddwCurrentWritePos = 0;
	buffers = 0;
	CurrentSoundTime = 0;

	nextWriteBlock = 0xffffffff;

	memset( meterTops, 0, sizeof( meterTops ) );
	memset( meterTopsTime, 0, sizeof( meterTopsTime ) );

	for( int i = -600; i < 600; i++ ) {
		float pt = i * 0.1f;
		volumesDB[i+600] = pow( 2.0f,( pt * ( 1.0f / 6.0f ) ) );
	}

	// make a 16 byte aligned finalMixBuffer
	finalMixBuffer = (float *) ( ( ( (int)realAccum ) + 15 ) & ~15 );

	graph = NULL;

	if ( !s_noSound.GetBool() ) {
		idSampleDecoder::Init();
		soundCache = new idSoundCache();
	}

	cmdSystem->AddCommand( "listSounds", ListSounds_f, CMD_FL_SOUND, "lists all sounds" );
	cmdSystem->AddCommand( "listSoundDecoders", ListSoundDecoders_f, CMD_FL_SOUND, "list active sound decoders" );
	cmdSystem->AddCommand( "reloadSounds", SoundReloadSounds_f, CMD_FL_SOUND|CMD_FL_CHEAT, "reloads all sounds" );
	cmdSystem->AddCommand( "testSound", TestSound_f, CMD_FL_SOUND | CMD_FL_CHEAT, "tests a sound", idCmdSystem::ArgCompletion_SoundName );
	cmdSystem->AddCommand( "s_restart", SoundSystemRestart_f, CMD_FL_SOUND, "restarts the sound system" );

	common->Printf( "sound system initialized.\n" );
	common->Printf( "--------------------------------------\n" );
}

/*
===============
idSoundSystemLocal::Shutdown
===============
*/
void idSoundSystemLocal::Shutdown() {
	ShutdownHW();

	// EAX or not, the list needs to be cleared
	EFXDatabase.Clear();

	// destroy all the sounds (hardware buffers as well)
	delete soundCache;
	soundCache = NULL;

	// HUMANHEAD
	fxList.DeleteContents( true );

	idSampleDecoder::Shutdown();

	subtitleList.Clear();
	subtitleHash.Free();
	// HUMANHEAD END
}

/*
===============
idSoundSystemLocal::InitHW
===============
*/
bool idSoundSystemLocal::InitHW() {

	if ( s_noSound.GetBool() ) {
		return false;
	}

	delete snd_audio_hw;
	snd_audio_hw = idAudioHardware::Alloc();

	if ( snd_audio_hw == NULL ) {
		return false;
	}

	// HUMANHEAD: the OpenAL device is opened here, so that s_restart can switch to it
	if ( !Sys_LoadOpenAL() || !IsEAXAvailable() ) {
		s_loadOpenALFailed.SetBool( true );
		s_deviceName.SetString( "" );
		s_useOpenAL.SetBool( false );
		s_useEAXReverb.SetBool( false );
		s_useEAXOcclusion.SetBool( false );
	}

	if ( s_useOpenAL.GetBool() ) {
		if ( !openalDevice ) {
			const char *name = s_deviceName.GetString();
			if ( idStr::Length( name ) ) {
				openalDevice = alcOpenDevice( (ALubyte *)name );
			}
		}

		common->Printf( "...creating AL device: " );
		if ( !openalDevice ) {
			openalDevice = alcOpenDevice( NULL );
		}
		if ( openalDevice ) {
		common->Printf( "succeeded\n" );

		common->Printf( "...creating AL context: " );
		if ( !openalContext ) {
			openalContext = alcCreateContext( openalDevice, NULL );
		}
		if ( openalContext ) {
		common->Printf( "succeeded\n" );

		common->Printf( "...making context current: " );
		if ( alcMakeContextCurrent( openalContext ) == AL_TRUE ) {
			common->Printf( "succeeded\n" );

			idStr::Copynz( openalDeviceName, (const char *)alcGetString( openalDevice, ALC_DEVICE_SPECIFIER ), sizeof( openalDeviceName ) );
			if ( !idStr::Icmp( openalDeviceName, "SoundBlaster Audigy" ) && !alIsExtensionPresent( ID_ALCHAR "EAX3.0" ) ) {
				idStr::Copynz( openalDeviceName, "SB Live Audio", sizeof( openalDeviceName ) );
			}
			common->Printf( "OpenAL: found %s\n", openalDeviceName );
			s_deviceName.SetString( openalDeviceName );

			// try to obtain EAX extensions
			if ( s_useEAXReverb.GetBool() && alIsExtensionPresent( ID_ALCHAR "EAX5.0" ) ) {
				s_useEAXOcclusion.SetBool( true );
				alEAXSet = (EAXSet)alGetProcAddress( ID_ALCHAR "EAXSet" );
				alEAXGet = (EAXGet)alGetProcAddress( ID_ALCHAR "EAXGet" );
				common->Printf( "OpenAL: found EAX 5.0 extension\n" );

				EAXSESSIONPROPERTIES session;
				session.ulEAXVersion = 6;	// EAX 5.0
				session.ulMaxActiveSends = 2;
				alEAXSet( &EAXPROPERTYID_EAX50_Context, EAXCONTEXT_EAXSESSION, 0, &session, sizeof( session ) );
				efxCurrentSlot = 6;

				for ( int i = 0; i < 4; i++ ) {
					GUID slots[4] = { EAXPROPERTYID_EAX50_FXSlot0, EAXPROPERTYID_EAX50_FXSlot1, EAXPROPERTYID_EAX50_FXSlot2, EAXPROPERTYID_EAX50_FXSlot3 };
					EAXFXSLOTPROPERTIES props;
					int environment;

					memset( &props, 0, sizeof( props ) );
					props.guidLoadEffect = EAX_REVERB_EFFECT;
					props.lVolume = 0;
					props.lLock = EAXFXSLOT_LOCKED;
					props.ulFlags = EAXFXSLOTFLAGS_ENVIRONMENT;
					props.lOcclusion = 0;
					props.flOcclusionLFRatio = 0.25f;
					environment = 0;

					alEAXSet( &slots[i], EAXFXSLOT_LOADEFFECT, 0, &props.guidLoadEffect, sizeof( GUID ) );
					alEAXSet( &slots[i], EAXFXSLOT_VOLUME, 0, &props.lVolume, sizeof( int ) );
					alEAXSet( &slots[i], EAXFXSLOT_LOCK, 0, &props.lLock, sizeof( int ) );
					alEAXSet( &slots[i], EAXFXSLOT_FLAGS, 0, &props.ulFlags, sizeof( int ) );
					alEAXSet( &slots[i], EAXFXSLOT_OCCLUSION, 0, &props.lOcclusion, sizeof( int ) );
					alEAXSet( &slots[i], EAXFXSLOT_OCCLUSIONLFRATIO, 0, &props.flOcclusionLFRatio, sizeof( float ) );
					alEAXSet( &slots[i], EAXREVERB_ENVIRONMENT, 0, &environment, sizeof( int ) );

					// see if the slot took it
					memset( &props, 0, sizeof( props ) );
					alEAXGet( &slots[i], EAXFXSLOT_ALLPARAMETERS, 0, &props, sizeof( props ) );
					efxSlotActive[i] = ( props.guidLoadEffect == EAX_REVERB_EFFECT && props.lLock == EAXFXSLOT_LOCKED );
					efxSlotObjects[i] = slots[i];
					efxSlotEnvironment[i] = -1;
				}
			} else if ( s_useEAXReverb.GetBool() && alIsExtensionPresent( ID_ALCHAR "EAX4.0" ) ) {
				s_useEAXOcclusion.SetBool( true );
				alEAXSet = (EAXSet)alGetProcAddress( ID_ALCHAR "EAXSet" );
				alEAXGet = (EAXGet)alGetProcAddress( ID_ALCHAR "EAXGet" );
				common->Printf( "OpenAL: found EAX 4.0 extension\n" );
				efxCurrentSlot = 5;

				for ( int i = 0; i < 4; i++ ) {
					GUID slots[4] = { EAXPROPERTYID_EAX40_FXSlot0, EAXPROPERTYID_EAX40_FXSlot1, EAXPROPERTYID_EAX40_FXSlot2, EAXPROPERTYID_EAX40_FXSlot3 };
					EAXFXSLOTPROPERTIES props;
					int environment;

					memset( &props, 0, sizeof( props ) );
					props.guidLoadEffect = EAX_REVERB_EFFECT;
					props.lVolume = 0;
					props.lLock = EAXFXSLOT_LOCKED;
					props.ulFlags = EAXFXSLOTFLAGS_ENVIRONMENT;
					environment = 0;

					alEAXSet( &slots[i], EAXFXSLOT_LOADEFFECT, 0, &props.guidLoadEffect, sizeof( GUID ) );
					alEAXSet( &slots[i], EAXFXSLOT_VOLUME, 0, &props.lVolume, sizeof( int ) );
					alEAXSet( &slots[i], EAXFXSLOT_LOCK, 0, &props.lLock, sizeof( int ) );
					alEAXSet( &slots[i], EAXFXSLOT_FLAGS, 0, &props.ulFlags, sizeof( int ) );
					alEAXSet( &slots[i], EAXREVERB_ENVIRONMENT, 0, &environment, sizeof( int ) );

					// see if the slot took it
					memset( &props, 0, sizeof( props ) );
					alEAXGet( &slots[i], EAXFXSLOT_ALLPARAMETERS, 0, &props, sizeof( props ) );
					efxSlotActive[i] = ( props.guidLoadEffect == EAX_REVERB_EFFECT && props.lLock == EAXFXSLOT_LOCKED );
					efxSlotObjects[i] = slots[i];
					efxSlotEnvironment[i] = -1;
				}
			} else if ( s_useEAXReverb.GetBool() ) {
				common->Printf( "OpenAL: EAX 4.0 or 5.0 extension not found\n" );
				s_useEAXReverb.SetBool( false );
				s_useEAXOcclusion.SetBool( false );
				alEAXSet = (EAXSet)NULL;
				alEAXGet = (EAXGet)NULL;
			}

			// try to obtain EAX-RAM extension - not required for operation
			if ( alIsExtensionPresent( ID_ALCHAR "EAX-RAM" ) == AL_TRUE ) {
				alEAXSetBufferMode = (EAXSetBufferMode)alGetProcAddress( ID_ALCHAR "EAXSetBufferMode" );
				alEAXGetBufferMode = (EAXGetBufferMode)alGetProcAddress( ID_ALCHAR "EAXGetBufferMode" );
				common->Printf( "OpenAL: found EAX-RAM extension, %dkB\\%dkB\n", alGetInteger( alGetEnumValue( ID_ALCHAR "AL_EAX_RAM_FREE" ) ) / 1024, alGetInteger( alGetEnumValue( ID_ALCHAR "AL_EAX_RAM_SIZE" ) ) / 1024 );
				s_decompressionLimit.SetInteger( 6 );
			} else {
				alEAXSetBufferMode = (EAXSetBufferMode)NULL;
				alEAXGetBufferMode = (EAXGetBufferMode)NULL;
				common->Printf( "OpenAL: EAX-RAM extension not found\n" );
				s_decompressionLimit.SetInteger( 1 );
			}

			ALuint handle;
			openalSourceCount = 0;
			ALuint mono = 0;

			while ( openalSourceCount < 256 ) {
				alGetError();
				alGenSources( 1, &handle );
				if ( alGetError() != AL_NO_ERROR ) {
					break;
				}
				// store in source array
				openalSources[openalSourceCount].handle = handle;
				openalSources[openalSourceCount].startTime = 0;
				openalSources[openalSourceCount].chan = NULL;
				openalSources[openalSourceCount].inUse = false;
				openalSources[openalSourceCount].looping = false;
				openalSources[openalSourceCount].stereo = false;

				// initialise sources
				alSourcef( handle, AL_ROLLOFF_FACTOR, 0.0f );
				alSourcef( handle, AL_PITCH, 1.0f );
				alSourcef( handle, AL_GAIN, 1.0f );
				alSourcef( handle, AL_MIN_GAIN, 0.0f );
				alSourcef( handle, AL_MAX_GAIN, 1.0f );
				alSourcei( handle, AL_LOOPING, AL_FALSE );
				alSource3f( handle, AL_VELOCITY, 0.0f, 0.0f, 0.0f );
				alSource3f( handle, AL_POSITION, 0.0f, 0.0f, 0.0f );
				alSource3f( handle, AL_DIRECTION, 0.0f, 0.0f, 0.0f );

				// found one source
				openalSourceCount++;
				mono++;
			}

			common->Printf( "OpenAL: found %d hardware voices\n", openalSourceCount );

			// a stereo sound takes two hardware voices, so give one up for each source kept for stereo
			int stereo = s_minStereo.GetInteger() * (int)openalSourceCount / 60;
			for ( int i = 0; i < stereo; i++ ) {
				alDeleteSources( 1, &openalSources[openalSourceCount - 1].handle );
				openalSources[openalSourceCount - 1].handle = NULL;
				openalSources[openalSourceCount - 1].startTime = 0;
				openalSources[openalSourceCount - 1].chan = NULL;
				openalSources[openalSourceCount - 1].inUse = false;
				openalSources[openalSourceCount - 1].looping = false;
				openalSources[openalSourceCount - 1].stereo = false;
				openalSources[i].stereo = true;
				openalSourceCount--;
				mono -= 2;
			}

			// keep some voices free
			for ( int i = 0; i < 3; i++ ) {
				alDeleteSources( 1, &openalSources[openalSourceCount - 1].handle );
				openalSources[openalSourceCount - 1].handle = NULL;
				openalSources[openalSourceCount - 1].startTime = 0;
				openalSources[openalSourceCount - 1].chan = NULL;
				openalSources[openalSourceCount - 1].inUse = false;
				openalSources[openalSourceCount - 1].looping = false;
				openalSources[openalSourceCount - 1].stereo = false;
				openalSourceCount--;
				mono--;
			}

			common->Printf( "OpenAL: found %d mono voices\n", mono );
			common->Printf( "OpenAL: found %d stereo voices\n", stereo );
		} else {
			common->Printf( "failed\n" );
			s_useOpenAL.SetBool( false );
			s_useEAXReverb.SetBool( false );
			s_useEAXOcclusion.SetBool( false );
		}
		} else {
			common->Printf( "failed\n" );
			s_useOpenAL.SetBool( false );
			s_useEAXReverb.SetBool( false );
			s_useEAXOcclusion.SetBool( false );
		}
		} else {
			common->Printf( "failed\n" );
			s_useOpenAL.SetBool( false );
			s_useEAXReverb.SetBool( false );
			s_useEAXOcclusion.SetBool( false );
		}
	}

	useOpenAL = s_useOpenAL.GetBool();
	useEAXReverb = s_useEAXReverb.GetBool();
	useEAXOcclusion = useEAXReverb && s_useEAXOcclusion.GetBool();
	// HUMANHEAD END

	if ( !useOpenAL ) {
		if ( !snd_audio_hw->Initialize() ) {
			delete snd_audio_hw;
			snd_audio_hw = NULL;
			return false;
		}

		if ( snd_audio_hw->GetNumberOfSpeakers() == 0 ) {
			return false;
		}
		// put the real number in there
		s_numberOfSpeakers.SetInteger( snd_audio_hw->GetNumberOfSpeakers() );
	} else {
		soundCache->ReloadSounds( true );	// HUMANHEAD
	}

	isInitialized = true;
	shutdown = false;

	return true;
}


/*
===============
idSoundSystemLocal::ShutdownHW
===============
*/
bool idSoundSystemLocal::ShutdownHW() {
	if ( !isInitialized ) {
		return false;
	}

	shutdown = true;		// don't do anything at AsyncUpdate() time
	Sys_Sleep( 100 );		// sleep long enough to make sure any async sound talking to hardware has returned

	common->Printf( "Shutting down sound hardware\n" );

	Sys_EnterCriticalSection();	// HUMANHEAD

	// HUMANHEAD: OpenAL goes down with the hardware
	if ( useOpenAL ) {
		efxloaded = false;

		for ( ALuint i = 0; i < openalSourceCount; i++ ) {
			// stop source
			if ( openalSources[i].chan ) {
				openalSources[i].chan->ALStop();
			} else {
				alSourceStop( openalSources[i].handle );
				alSourcei( openalSources[i].handle, AL_BUFFER, 0 );
			}

			// delete source
			alDeleteSources( 1, &openalSources[i].handle );

			// clear entry in source array
			openalSources[i].handle = NULL;
			openalSources[i].startTime = 0;
			openalSources[i].chan = NULL;
			openalSources[i].inUse = false;
			openalSources[i].looping = false;
		}

		soundCache->PurgeSounds( true );

		alEAXSetBufferMode = (EAXSetBufferMode)NULL;
		alEAXGetBufferMode = (EAXGetBufferMode)NULL;
		alEAXSet = (EAXSet)NULL;
		alEAXGet = (EAXGet)NULL;

		if ( openalContext ) {
			alcDestroyContext( openalContext );
			openalContext = NULL;
		}
		if ( openalDevice ) {
			alcCloseDevice( openalDevice );
			openalDevice = NULL;
		}

		Sys_FreeOpenAL();
	}

	useOpenAL = false;
	useEAXReverb = false;
	useEAXOcclusion = false;
	EAXAvailable = -1;
	// HUMANHEAD END

	delete snd_audio_hw;
	snd_audio_hw = NULL;

	isInitialized = false;

	if ( graph ) {
		Mem_Free( graph );
		graph = NULL;
	}

	Sys_LeaveCriticalSection();	// HUMANHEAD

	return true;
}

/*
===============
idSoundSystemLocal::GetCurrent44kHzTime
===============
*/
int idSoundSystemLocal::GetCurrent44kHzTime( void ) const {
	if ( snd_audio_hw ) {
		return CurrentSoundTime;
	} else {
		// NOTE: this would overflow 31bits within about 1h20 ( not that important since we get a snd_audio_hw right away pbly )
		//return ( ( Sys_Milliseconds()*441 ) / 10 ) * 4; 
		return idMath::FtoiFast( (float)Sys_Milliseconds() * 176.4f );
	}
}

/*
===================
idSoundSystemLocal::ClearBuffer
===================
*/
void idSoundSystemLocal::ClearBuffer( void ) {

	// check to make sure hardware actually exists
	if ( !snd_audio_hw ) {
		return;
	}

	short *fBlock;
	ulong fBlockLen;

	if ( !snd_audio_hw->Lock( (void **)&fBlock, &fBlockLen ) ) {
		return;
	}

	if ( fBlock ) {
		SIMDProcessor->Memset( fBlock, 0, fBlockLen );
		snd_audio_hw->Unlock( fBlock, fBlockLen );
	}
}

/*
===================
idSoundSystemLocal::AsyncMix
Mac OSX version. The system uses it's own thread and an IOProc callback
===================
*/
int idSoundSystemLocal::AsyncMix( int soundTime, float *mixBuffer ) {
	int	inTime, numSpeakers;

	if ( !isInitialized || shutdown || !snd_audio_hw ) {
		return 0;
	}

	inTime = Sys_Milliseconds();
	numSpeakers = snd_audio_hw->GetNumberOfSpeakers();
	
	// let the active sound world mix all the channels in unless muted or avi demo recording
	if ( !muted && currentSoundWorld && !currentSoundWorld->fpa[0] && !currentSoundWorld->IsPaused() ) {	// HUMANHEAD: not when paused
		currentSoundWorld->MixLoop( soundTime, numSpeakers, mixBuffer );
	}

	CurrentSoundTime = soundTime;
	
	return Sys_Milliseconds() - inTime;
}

/*
===================
idSoundSystemLocal::AsyncUpdate
called from async sound thread when com_asyncSound == 1 ( Windows )
===================
*/
int idSoundSystemLocal::AsyncUpdate( int inTime ) {

	if ( !isInitialized || shutdown || !snd_audio_hw ) {
		return 0;
	}

	ulong dwCurrentWritePos = 0;	// HUMANHEAD
	dword dwCurrentBlock;

	// If not using openal, get actual playback position from sound hardware
	if ( useOpenAL ) {
		// here we do it in samples ( overflows in 27 hours or so )
		dwCurrentWritePos = idMath::Ftol( (float)Sys_Milliseconds() * 44.1f ) % ( MIXBUFFER_SAMPLES * ROOM_SLICES_IN_BUFFER );
		dwCurrentBlock = dwCurrentWritePos / MIXBUFFER_SAMPLES;
	} else {
		// and here in bytes
		// get the current byte position in the buffer where the sound hardware is currently reading
		if ( !snd_audio_hw->GetCurrentPosition( &dwCurrentWritePos ) ) {
			return 0;
		}
		// mixBufferSize is in bytes
		dwCurrentBlock = dwCurrentWritePos / snd_audio_hw->GetMixBufferSize();
	}

	if ( nextWriteBlock == 0xffffffff ) {
		nextWriteBlock = dwCurrentBlock;
	}

	if ( dwCurrentBlock != nextWriteBlock ) {
		return 0;
	}

	// lock the buffer so we can actually write to it
	short *fBlock = NULL;
	ulong fBlockLen = 0;
	if ( !useOpenAL ) {
		snd_audio_hw->Lock( (void **)&fBlock, &fBlockLen );
		if ( !fBlock ) {
			return 0;
		}
	}

	int j;
	soundStats.runs++;
	soundStats.activeSounds = 0;

	int	numSpeakers = snd_audio_hw->GetNumberOfSpeakers();

	nextWriteBlock++;
	nextWriteBlock %= ROOM_SLICES_IN_BUFFER;

	int newPosition = nextWriteBlock * MIXBUFFER_SAMPLES;

	if ( newPosition < olddwCurrentWritePos ) {
		buffers++;					// buffer wrapped
	}

	// nextWriteSample is in multi-channel samples inside the buffer
	int	nextWriteSamples = nextWriteBlock * MIXBUFFER_SAMPLES;

	olddwCurrentWritePos = newPosition;

	// newSoundTime is in multi-channel samples since the sound system was started
	int newSoundTime = ( buffers * MIXBUFFER_SAMPLES * ROOM_SLICES_IN_BUFFER ) + nextWriteSamples;
	
	// check for impending overflow
	// FIXME: we don't handle sound wrap-around correctly yet
	if ( newSoundTime > 0x6fffffff ) {
		buffers = 0;
	}

	if ( (newSoundTime - CurrentSoundTime) > (int)MIXBUFFER_SAMPLES ) {
		soundStats.missedWindow++;
	}

	if ( !useOpenAL ) {	// HUMANHEAD: the context is not suspended while mixing
		// clear the buffer for all the mixing output
		SIMDProcessor->Memset( finalMixBuffer, 0, MIXBUFFER_SAMPLES * sizeof(float) * numSpeakers );
	}

	// let the active sound world mix all the channels in unless muted or avi demo recording
	if ( !muted && currentSoundWorld && !currentSoundWorld->fpa[0] && !currentSoundWorld->IsPaused() ) {	// HUMANHEAD: not when paused
		currentSoundWorld->MixLoop( newSoundTime, numSpeakers, finalMixBuffer );
	}

	if ( !useOpenAL ) {
		short *dest = fBlock + nextWriteSamples * numSpeakers;

		SIMDProcessor->MixedSoundToSamples( dest, finalMixBuffer, MIXBUFFER_SAMPLES * numSpeakers );

		// allow swapping the left / right speaker channels for people with miswired systems
		if ( numSpeakers == 2 && s_reverse.GetBool() ) {
			for( j = 0; j < MIXBUFFER_SAMPLES; j++ ) {
				short temp = dest[j*2];
				dest[j*2] = dest[j*2+1];
				dest[j*2+1] = temp;
			}
		}
		snd_audio_hw->Unlock( fBlock, fBlockLen );
	}

	CurrentSoundTime = newSoundTime;

	soundStats.timeinprocess = Sys_Milliseconds() - inTime;

	return soundStats.timeinprocess;
}

/*
===================
idSoundSystemLocal::AsyncUpdateWrite
sound output using a write API. all the scheduling based on time
we mix MIXBUFFER_SAMPLES at a time, but we feed the audio device with smaller chunks (and more often)
called by the sound thread when com_asyncSound is 3 ( Linux )
===================
*/
int idSoundSystemLocal::AsyncUpdateWrite( int inTime ) {

	if ( !isInitialized || shutdown || !snd_audio_hw ) {
		return 0;
	}

	if ( !useOpenAL ) {
		snd_audio_hw->Flush();
	}

	unsigned int dwCurrentBlock = (unsigned int)( inTime * 44.1f / MIXBUFFER_SAMPLES );

	if ( nextWriteBlock == 0xffffffff ) {
		nextWriteBlock = dwCurrentBlock;
	}

	if ( dwCurrentBlock < nextWriteBlock ) {
		return 0;
	}

	if ( nextWriteBlock != dwCurrentBlock ) {
		Sys_Printf( "missed %d sound updates\n", dwCurrentBlock - nextWriteBlock );
	}

	int sampleTime = dwCurrentBlock * MIXBUFFER_SAMPLES;	
	int numSpeakers = snd_audio_hw->GetNumberOfSpeakers();

	if ( !useOpenAL ) {	// HUMANHEAD: the context is not suspended while mixing
		// clear the buffer for all the mixing output
		SIMDProcessor->Memset( finalMixBuffer, 0, MIXBUFFER_SAMPLES * sizeof(float) * numSpeakers );
	}

	// let the active sound world mix all the channels in unless muted or avi demo recording
	if ( !muted && currentSoundWorld && !currentSoundWorld->fpa[0] && !currentSoundWorld->IsPaused() ) {	// HUMANHEAD: not when paused
		currentSoundWorld->MixLoop( sampleTime, numSpeakers, finalMixBuffer );
	}

	if ( !useOpenAL ) {
		short *dest = snd_audio_hw->GetMixBuffer();

		SIMDProcessor->MixedSoundToSamples( dest, finalMixBuffer, MIXBUFFER_SAMPLES * numSpeakers );

		// allow swapping the left / right speaker channels for people with miswired systems
		if ( numSpeakers == 2 && s_reverse.GetBool() ) {
			int j;
			for( j = 0; j < MIXBUFFER_SAMPLES; j++ ) {
				short temp = dest[j*2];
				dest[j*2] = dest[j*2+1];
				dest[j*2+1] = temp;
			}
		}
		snd_audio_hw->Write( false );
	}

	// only move to the next block if the write was successful
	nextWriteBlock = dwCurrentBlock + 1;
	CurrentSoundTime = sampleTime;

	return Sys_Milliseconds() - inTime;
}

/*
===================
idSoundSystemLocal::dB2Scale
===================
*/
float idSoundSystemLocal::dB2Scale( const float val ) const {
	if ( val == 0.0f ) {
		return 1.0f;				// most common
	} else if ( val <= -60.0f ) {
		return 0.0f;
	} else if ( val >= 60.0f ) {
		return powf( 2.0f, val * ( 1.0f / 6.0f ) ); 
	}
	int ival = (int)( ( val + 60.0f ) * 10.0f );
	return volumesDB[ival];
}

/*
===================
idSoundSystemLocal::ImageForTime
===================
*/
cinData_t idSoundSystemLocal::ImageForTime( const int milliseconds, const bool waveform ) {
	cinData_t ret;
	int i, j;

	if ( !isInitialized || !snd_audio_hw ) {
		memset( &ret, 0, sizeof( ret ) );
		return ret;
	}

	Sys_EnterCriticalSection();

	if ( !graph ) {
		graph = (dword *)Mem_Alloc( 256*128 * 4);
	}
	memset( graph, 0, 256*128 * 4 );
	float *accum = finalMixBuffer;	// unfortunately, these are already clamped
	int time = Sys_Milliseconds();

	int numSpeakers = snd_audio_hw->GetNumberOfSpeakers();

	if ( !waveform ) {
		for( j = 0; j < numSpeakers; j++ ) {
			int meter = 0;
			for( i = 0; i < MIXBUFFER_SAMPLES; i++ ) {
				float result = idMath::Fabs(accum[i*numSpeakers+j]);
				if ( result > meter ) {
					meter = result;
				}
			}

			meter /= 256;		// 32768 becomes 128
			if ( meter > 128 ) {
				meter = 128;
			}
			int offset;
			int xsize;
			if ( numSpeakers == 6 ) {
				offset = j * 40;
				xsize = 20;
			} else {
				offset = j * 128;
				xsize = 63;
			}
			int x,y;
			dword color = 0xff00ff00;
			for ( y = 0; y < 128; y++ ) {
				for ( x = 0; x < xsize; x++ ) {
					graph[(127-y)*256 + offset + x ] = color;
				}
#if 0
				if ( y == 80 ) {
					color = 0xff00ffff;
				} else if ( y == 112 ) {
					color = 0xff0000ff;
				}
#endif
				if ( y > meter ) {
					break;
				}
			}

			if ( meter > meterTops[j] ) {
				meterTops[j] = meter;
				meterTopsTime[j] = time + s_meterTopTime.GetInteger();
			} else if ( time > meterTopsTime[j] && meterTops[j] > 0 ) {
				meterTops[j]--;
				if (meterTops[j]) {
					meterTops[j]--;
				}
			}
		}

		for( j = 0; j < numSpeakers; j++ ) {
			int meter = meterTops[j];

			int offset;
			int xsize;
			if ( numSpeakers == 6 ) {
				offset = j*40;
				xsize = 20;
			} else {
				offset = j*128;
				xsize = 63;
			}
			int x,y;
			dword color;
			if ( meter <= 80 ) {
				color = 0xff007f00;
			} else if ( meter <= 112 ) {
				color = 0xff007f7f;
			} else {
				color = 0xff00007f;
			}
			for ( y = meter; y < 128 && y < meter + 4; y++ ) {
				for ( x = 0; x < xsize; x++ ) {
					graph[(127-y)*256 + offset + x ] = color;
				}
			}
		}
	} else {
		dword colors[] = { 0xff007f00, 0xff007f7f, 0xff00007f, 0xff00ff00, 0xff00ffff, 0xff0000ff };

		for( j = 0; j < numSpeakers; j++ ) {
			int xx = 0;
			float fmeter;
			int step = MIXBUFFER_SAMPLES / 256;
			for( i = 0; i < MIXBUFFER_SAMPLES; i += step ) {
				fmeter = 0.0f;
				for( int x = 0; x < step; x++ ) {
					float result = accum[(i+x)*numSpeakers+j];
					result = result / 32768.0f;
					fmeter += result;
				}
				fmeter /= 4.0f;
				if ( fmeter < -1.0f ) {
					fmeter = -1.0f;
				} else if ( fmeter > 1.0f ) {
					fmeter = 1.0f;
				}
				int meter = (fmeter * 63.0f);
				graph[ (meter + 64) * 256 + xx ] = colors[j];

				if ( meter < 0 ) {
					meter = -meter;
				}
				if ( meter > meterTops[xx] ) {
					meterTops[xx] = meter;
					meterTopsTime[xx] = time + 100;
				} else if ( time>meterTopsTime[xx] && meterTops[xx] > 0 ) {
					meterTops[xx]--;
					if ( meterTops[xx] ) {
						meterTops[xx]--;
					}
				}
				xx++;
			}
		}
		for( i = 0; i < 256; i++ ) {
			int meter = meterTops[i];
			for ( int y = -meter; y < meter; y++ ) {
				graph[ (y+64)*256 + i ] = colors[j];
			}
		}
	}
	ret.imageHeight = 128;
	ret.imageWidth = 256;
	ret.image = (unsigned char *)graph;

	Sys_LeaveCriticalSection();

	return ret;
}

/*
===================
idSoundSystemLocal::GetSoundDecoderInfo
===================
*/
int idSoundSystemLocal::GetSoundDecoderInfo( int index, soundDecoderInfo_t &decoderInfo ) {
	int i, j, firstEmitter, firstChannel;
	idSoundWorldLocal *sw = soundSystemLocal.currentSoundWorld;

	if ( index < 0 ) {
		firstEmitter = 0;
		firstChannel = 0;
	} else {
		firstEmitter = index / SOUND_MAX_CHANNELS;
		firstChannel = index - firstEmitter * SOUND_MAX_CHANNELS + 1;
	}

	for ( i = firstEmitter; i < sw->emitters.Num(); i++ ) {
		idSoundEmitterLocal *sound = sw->emitters[i];

		if ( !sound ) {
			continue;
		}

		// run through all the channels
		for ( j = firstChannel; j < SOUND_MAX_CHANNELS; j++ ) {
			idSoundChannel	*chan = &sound->channels[j];

			if ( chan->decoder == NULL ) {
				continue;
			}

			idSoundSample *sample = chan->decoder->GetSample();

			if ( sample == NULL ) {
				continue;
			}

			decoderInfo.name = sample->name;
			decoderInfo.format = ( sample->objectInfo.wFormatTag == WAVE_FORMAT_TAG_OGG ) ? "OGG" : "WAV";
			decoderInfo.numChannels = sample->objectInfo.nChannels;
			decoderInfo.numSamplesPerSecond = sample->objectInfo.nSamplesPerSec;
			decoderInfo.num44kHzSamples = sample->LengthIn44kHzSamples();
			decoderInfo.numBytes = sample->objectMemSize;
			decoderInfo.looping = ( chan->parms.soundShaderFlags & SSF_LOOPING ) != 0;
			decoderInfo.lastVolume = chan->lastVolume;
			decoderInfo.start44kHzTime = chan->trigger44kHzTime;
			decoderInfo.current44kHzTime = soundSystemLocal.GetCurrent44kHzTime();

			return ( i * SOUND_MAX_CHANNELS + j );
		}

		firstChannel = 0;
	}
	return -1;
}

/*
===================
idSoundSystemLocal::AllocSoundWorld
===================
*/
idSoundWorld *idSoundSystemLocal::AllocSoundWorld( idRenderWorld *rw ) {
	idSoundWorldLocal	*local = new idSoundWorldLocal;

	local->Init( rw );

	return local;
}

/*
===================
idSoundSystemLocal::SetMute
===================
*/
void idSoundSystemLocal::SetMute( bool muteOn ) {
	muted = muteOn;
}

/*
===================
idSoundSystemLocal::SamplesToMilliseconds
===================
*/
int idSoundSystemLocal::SamplesToMilliseconds( int samples ) const {
	return ( samples / (PRIMARYFREQ/1000) );
}

/*
===================
idSoundSystemLocal::SamplesToMilliseconds
===================
*/
int idSoundSystemLocal::MillisecondsToSamples( int ms ) const {
	return ( ms * (PRIMARYFREQ/1000) );
}

/*
===================
idSoundSystemLocal::SetPlayingSoundWorld

specifying NULL will cause silence to be played
===================
*/
void idSoundSystemLocal::SetPlayingSoundWorld( idSoundWorld *soundWorld ) {
	currentSoundWorld = static_cast<idSoundWorldLocal *>(soundWorld);
}

/*
===================
idSoundSystemLocal::GetPlayingSoundWorld
===================
*/
idSoundWorld *idSoundSystemLocal::GetPlayingSoundWorld( void ) {
	return currentSoundWorld;
}

/*
===================
idSoundSystemLocal::GetSubtitleIndex

HUMANHEAD: written from the Mac binary. Returns the 1-based index of the
subtitle list for a sound, adding an empty one the first time a sound is seen.
Sounds are keyed by lower case path without extension.
===================
*/
static void MakeSoundNameCanonical( const char *soundName, char *name, int size ) {
	int		extension = -1;
	int		i;

	for ( i = 0; i < size; i++ ) {
		if ( !soundName[i] ) {
			break;
		}
		int c = soundName[i];
		if ( c == '\\' ) {
			name[i] = '/';
		} else if ( c == '.' ) {
			extension = i;
			name[i] = '.';
		} else {
			name[i] = idStr::ToLower( c );
		}
	}
	if ( extension != -1 ) {
		name[extension] = '\0';
	} else {
		name[i] = '\0';
	}
}

int idSoundSystemLocal::GetSubtitleIndex( const char *soundName ) {
	char	name[1024];
	int		i;

	MakeSoundNameCanonical( soundName, name, sizeof( name ) );

	int key = subtitleHash.GenerateKey( name, false );
	for ( i = subtitleHash.First( key ); i >= 0; i = subtitleHash.Next( i ) ) {
		if ( !subtitleList[i].soundName.Icmp( name ) ) {
			return i + 1;
		}
	}

	soundSubtitleList_t newList;
	newList.soundName = soundName;
	i = subtitleList.Append( newList );
	subtitleHash.Add( key, i );
	return i + 1;
}

/*
===================
idSoundSystemLocal::SetSubtitleData

HUMANHEAD: written from the Mac binary; indexes are 1-based
===================
*/
void idSoundSystemLocal::SetSubtitleData( int subIndex, int subNum, const char *subText, float subTime, int subChannel ) {
	subIndex--;	// HUMANHEAD: both are 1-based
	subNum--;
	idList<soundSub_t> &subs = subtitleList[subIndex].subList;
	soundSub_t blank;
	memset( &blank, 0, sizeof( blank ) );
	while ( subs.Num() <= subNum ) {
		subs.Append( blank );
	}
	subs[subNum].subText = subText;
	subs[subNum].subTime = subTime;
	subs[subNum].subChannel = subChannel;
}

/*
===================
idSoundSystemLocal::GetSubNameFromIndex

HUMANHEAD: written from the Mac binary; the index is 1-based
===================
*/
const char *idSoundSystemLocal::GetSubNameFromIndex( int subIndex ) {
	return subtitleList[subIndex-1].soundName.c_str();
}

/*
===================
idSoundSystemLocal::GetSubtitle

HUMANHEAD: written from the Mac binary; both indexes are 1-based
===================
*/
soundSub_t *idSoundSystemLocal::GetSubtitle( int subIndex, int subNum ) {
	return &subtitleList[subIndex-1].subList[subNum-1];
}

/*
===================
idSoundSystemLocal::BeginLevelLoad
===================
*/

void idSoundSystemLocal::BeginLevelLoad( bool reloadingSameMap ) {
	if ( reloadingSameMap ) {	// HUMANHEAD: keep sounds when reloading the same map
		return;
	}
	if ( !isInitialized ) {
		return;
	}
	soundCache->BeginLevelLoad();
	
	if ( efxloaded ) {
		EFXDatabase.UnloadFile();
		efxloaded = false;
	}
}

/*
===================
idSoundSystemLocal::EndLevelLoad
===================
*/
void idSoundSystemLocal::EndLevelLoad( const char *mapstring ) {
	if ( !isInitialized ) {
		return;
	}
	soundCache->EndLevelLoad( mapstring );

	idStr efxname( "efxs/" );
	idStr mapname( mapstring );

	mapname.SetFileExtension( ".efx" );
	mapname.StripPath();
	efxname += mapname;

	efxloaded = EFXDatabase.LoadFile( efxname );

	if ( efxloaded ) {
		common->Printf("sound: found %s\n", efxname.c_str() );
	} else {
		common->Printf("sound: missing %s\n", efxname.c_str() );
	}
}

/*
===================
idSoundSystemLocal::AllocOpenALSource
===================
*/
ALuint idSoundSystemLocal::AllocOpenALSource( idSoundChannel *chan, bool looping, bool stereo ) {
	int timeOldestZeroVolSingleShot = Sys_Milliseconds();
	int timeOldestZeroVolLooping = Sys_Milliseconds();
	int timeOldestSingle = Sys_Milliseconds();
	int iOldestZeroVolSingleShot = -1;
	int iOldestZeroVolLooping = -1;
	int iOldestSingle = -1;
	int iUnused = -1;
	int index = -1;
	ALuint i;	// HUMANHEAD: unsigned in the Mac binary

	// Grab current msec time
	int time = Sys_Milliseconds();

	// Cycle through all sources
	for ( i = 0; i < openalSourceCount; i++ ) {
		// HUMANHEAD: mono and stereo voices are kept apart
		if ( openalSources[i].stereo != stereo ) {
			continue;
		}
		// Use any unused source first,
		// Then find oldest single shot quiet source,
		// Then find oldest looping quiet source and
		// Lastly find oldest single shot non quiet source..
		if ( !openalSources[i].inUse ) {
			iUnused = i;
			break;
		}  else if ( !openalSources[i].looping && openalSources[i].chan && openalSources[i].chan->lastVolume < SND_EPSILON ) {
			if ( openalSources[i].startTime < timeOldestZeroVolSingleShot ) {
				timeOldestZeroVolSingleShot = openalSources[i].startTime;
				iOldestZeroVolSingleShot = i;
			}
		} else if ( openalSources[i].looping && openalSources[i].chan && openalSources[i].chan->lastVolume < SND_EPSILON ) {
			if ( openalSources[i].startTime < timeOldestZeroVolLooping ) {
				timeOldestZeroVolLooping = openalSources[i].startTime;
				iOldestZeroVolLooping = i;
			}
		} else if ( !openalSources[i].looping ) {
			if ( openalSources[i].startTime < timeOldestSingle ) {
				timeOldestSingle = openalSources[i].startTime;
				iOldestSingle = i;
			}
		}
	}

	if ( iUnused != -1 ) {
		index = iUnused;
	} else if ( iOldestZeroVolSingleShot != - 1 ) {
		index = iOldestZeroVolSingleShot;
	} else if ( iOldestZeroVolLooping != -1 ) {
		index = iOldestZeroVolLooping;
	} else if ( iOldestSingle != -1 ) {
		index = iOldestSingle;
	}

	if ( index != -1 ) {
		// stop the channel that is being ripped off
		if ( openalSources[index].chan ) {
			// stop the channel only when not looping
			if ( !openalSources[index].looping ) {
				openalSources[index].chan->Stop();
			} else {
				openalSources[index].chan->triggered = true;
			}

			// Free hardware resources
			openalSources[index].chan->ALStop();
		}

		// Initialize structure
		openalSources[index].startTime = time;
		openalSources[index].chan = chan;
		openalSources[index].inUse = true;
		openalSources[index].looping = looping;

		return openalSources[index].handle;
	} else {
		return (ALuint)-1;
	}
}

/*
===================
idSoundSystemLocal::FreeOpenALSource
===================
*/
void idSoundSystemLocal::FreeOpenALSource( ALuint handle ) {
	ALuint i;	// HUMANHEAD: unsigned in the Mac binary
	for ( i = 0; i < openalSourceCount; i++ ) {
		if ( openalSources[i].handle == handle ) {
			if ( openalSources[i].chan ) {
				openalSources[i].chan->openalSource = (ALuint)-1;
			}
#if ID_OPENAL
			// Reset source EAX ROOM level when freeing stereo source
			if ( openalSources[i].stereo && alEAXSet ) {
				long Room = EAXSOURCE_DEFAULTROOM;
				alEAXSet( &EAXPROPERTYID_EAX50_Source, EAXSOURCE_ROOM, openalSources[i].handle, &Room, sizeof(Room));	// HUMANHEAD: EAX 5.0 property set
			}
#endif
			// Initialize structure
			openalSources[i].startTime = 0;
			openalSources[i].chan = NULL;
			openalSources[i].inUse = false;
			openalSources[i].looping = false;
		}
	}
}

/*
============================================================
SoundFX and misc effects
============================================================
*/

/*
===================
idSoundSystemLocal::ProcessSample
===================
*/
void SoundFX_Lowpass::ProcessSample( float* in, float* out ) {
	float c, a1, a2, a3, b1, b2;
	float resonance = idSoundSystemLocal::s_enviroSuitCutoffQ.GetFloat();
	float cutoffFrequency = idSoundSystemLocal::s_enviroSuitCutoffFreq.GetFloat();

	Initialize();

	c = 1.0 / idMath::Tan16( idMath::PI * cutoffFrequency / 44100 );

	// compute coefs
	a1 = 1.0 / ( 1.0 + resonance * c + c * c );
	a2 = 2* a1;
	a3 = a1;
	b1 = 2.0 * ( 1.0 - c * c) * a1;
	b2 = ( 1.0 - resonance * c + c * c ) * a1;

	// compute output value
	out[0] = a1 * in[0] + a2 * in[-1] + a3 * in[-2] - b1 * out[-1] - b2 * out[-2];
}

void SoundFX_LowpassFast::ProcessSample( float* in, float* out ) {
	// compute output value
	out[0] = a1 * in[0] + a2 * in[-1] + a3 * in[-2] - b1 * out[-1] - b2 * out[-2];
}

void SoundFX_LowpassFast::SetParms( float p1, float p2, float p3 ) {
	float c;

	// set the vars
	freq = p1;
	res = p2;

	// precompute the coefs
	c = 1.0 / idMath::Tan( idMath::PI * freq / 44100 );

	// compute coefs
	a1 = 1.0 / ( 1.0 + res * c + c * c );
	a2 = 2* a1;
	a3 = a1;

	b1 = 2.0 * ( 1.0 - c * c) * a1;
	b2 = ( 1.0 - res * c + c * c ) * a1;
}

void SoundFX_Comb::Initialize() {
	if ( initialized )
		return;

	initialized = true;
	maxlen = 50000;
	buffer = (float *)Mem_Alloc( maxlen * sizeof( float ) );	// HUMANHEAD: the original calls Mem_Alloc here
	memset( buffer, 0, maxlen * sizeof( float ) );	// HUMANHEAD
	currentTime = 0;
}

void SoundFX_Comb::ProcessSample( float* in, float* out ) {
	float gain = idSoundSystemLocal::s_reverbFeedback.GetFloat();
	int len = idSoundSystemLocal::s_reverbTime.GetFloat() + param;
	if ( len == 0 ) {	// HUMANHEAD: avoid a zero-length delay line
		len = 1;
	}

	Initialize();

	// sum up and output
	out[0] = buffer[currentTime];
	buffer[currentTime] = buffer[currentTime] * gain + in[0];

	// increment current time
	currentTime++;
	if ( currentTime >= len )
		currentTime -= len;
}

/*
===================
idSoundSystemLocal::DoEnviroSuit
===================
*/
void idSoundSystemLocal::DoEnviroSuit( float* samples, int numSamples, int numSpeakers ) {
	float out[10000], *out_p = out + 2;
	float in[10000], *in_p = in + 2;

	assert( !idSoundSystemLocal::useOpenAL );

	if ( !fxList.Num() ) {
		for ( int i = 0; i < 6; i++ ) {
			SoundFX* fx;

			// lowpass filter
			fx = new SoundFX_Lowpass();
			fx->SetChannel( i );
			fxList.Append( fx );

			// comb
			fx = new SoundFX_Comb();
			fx->SetChannel( i );
			fx->SetParameter( i * 100 );
			fxList.Append( fx );

			// comb
			fx = new SoundFX_Comb();
			fx->SetChannel( i );
			fx->SetParameter( i * 100 + 5 );
			fxList.Append( fx );
		}
	}

	for ( int i = 0; i < numSpeakers; i++ ) {
		int j;

		// restore previous samples
		memset( in, 0, 10000 * sizeof( float ) );
		memset( out, 0, 10000 * sizeof( float ) );

		// fx loop
		for ( int k = 0; k < fxList.Num(); k++ ) {
			SoundFX* fx = fxList[k];

			// skip if we're not the right channel
			if ( fx->GetChannel() != i )
				continue;

			// get samples and continuity
			fx->GetContinuitySamples( in_p[-1], in_p[-2], out_p[-1], out_p[-2] );
			for ( j = 0; j < numSamples; j++ ) {
				in_p[j] = samples[j * numSpeakers + i] * s_enviroSuitVolumeScale.GetFloat();
			}

			// process fx loop
			for ( j = 0; j < numSamples; j++ ) {
				fx->ProcessSample( in_p + j, out_p + j );
			}

			// store samples and continuity
			fx->SetContinuitySamples( in_p[numSamples-2], in_p[numSamples-3], out_p[numSamples-2], out_p[numSamples-3] );

			for ( j = 0; j < numSamples; j++ ) {
				samples[j * numSpeakers + i] = out_p[j];
			}
		}
	}
}

/*
=================
idSoundSystemLocal::PrintMemInfo
=================
*/
void idSoundSystemLocal::PrintMemInfo( MemInfo_t *mi ) {
	soundCache->PrintMemInfo( mi );
}

/*
===============
idSoundSystemLocal::EAXAvailable
===============
*/
int idSoundSystemLocal::IsEAXAvailable( void ) {
#if defined( MACOS_X )	// HUMANHEAD: no EAX on the Mac
	return 0;
#elif !ID_OPENAL
	return -1;
#else
	ALCdevice	*device = NULL;
	ALCcontext	*context;

	if ( EAXAvailable != -1 ) {
		return EAXAvailable;
	}

	if ( !Sys_LoadOpenAL() ) {
		EAXAvailable = 0;
		return 0;
	}

	// when dynamically loading the OpenAL subsystem, we need to get a context before alIsExtensionPresent would work
	// HUMANHEAD: on the device the player picked, if there is one
	const char *name = s_deviceName.GetString();
	if ( idStr::Length( name ) ) {
		device = alcOpenDevice( (ALubyte *)name );
	}
	common->Printf( "...creating AL device: " );
	if ( !device ) {
		device = alcOpenDevice( NULL );
	}
	if ( device ) {
		common->Printf( "succeeded\n" );
		common->Printf( "...creating AL context: " );
		context = alcCreateContext( device, NULL );
		if ( context ) {
			common->Printf( "succeeded\n" );
			common->Printf( "...making context current: " );
			if ( alcMakeContextCurrent( context ) == ALC_TRUE ) {
				common->Printf( "succeeded\n" );
				if ( alIsExtensionPresent( ID_ALCHAR "EAX4.0" ) || alIsExtensionPresent( ID_ALCHAR "EAX5.0" ) ) {
					EAXAvailable = 1;
				} else {
					EAXAvailable = 0;
				}
			} else {
				common->Printf( "failed\n" );
			}
			alcDestroyContext( context );
		} else {
			common->Printf( "failed\n" );
		}
		alcCloseDevice( device );
	} else {
		common->Printf( "failed\n" );
	}

	if ( EAXAvailable == 0 ) {
		Sys_FreeOpenAL();
	}
	return EAXAvailable;
#endif
}

/*
===================
idSoundSystemLocal::GetDeviceName

HUMANHEAD: the names stay in deviceName; the last one is always empty
===================
*/
const char *idSoundSystemLocal::GetDeviceName( int index ) {
#if !ID_OPENAL
	return NULL;
#else
	if ( idStr::Length( defaultDeviceName ) ) {
		const char *name = deviceName[Min( index, 7 )];
		// the driver's own names for its software mixers
		if ( !idStr::Icmp( name, "Generic Software" ) || !idStr::Icmp( name, "DirectSound" ) || !idStr::Icmp( name, "MMSYSTEM" ) ) {
			return deviceName[7];
		}
		return deviceName[Min( index, 7 )];
	}

	if ( !Sys_LoadOpenAL() ) {
		return deviceName[0];
	}

	common->Printf( "...checking for ALC_ENUMERATION_EXT: " );
	if ( alcIsExtensionPresent && alcIsExtensionPresent( NULL, (ALubyte *)"ALC_ENUMERATION_EXT" ) == ALC_TRUE ) {
		common->Printf( "succeeded\n" );

		// a list of names, each with its own terminator
		const char *list = (const char *)alcGetString( NULL, ALC_DEVICE_SPECIFIER );
		int pos = 0;
		for ( int i = 0; i < 6; i++ ) {
			idStr::Copynz( deviceName[i], &list[pos], sizeof( deviceName[i] ) );
			if ( list[pos] ) {
				pos += idStr::Length( &list[pos] ) + 1;
			}
		}
		idStr::Copynz( defaultDeviceName, (const char *)alcGetString( NULL, ALC_DEFAULT_DEVICE_SPECIFIER ), 128 );
	} else {
		common->Printf( "failed\n" );

		// without the extension there is only the device that opens by itself
		common->Printf( "...creating AL device: " );
		ALCdevice *device = alcOpenDevice( NULL );
		if ( device ) {
			common->Printf( "succeeded\n" );
			common->Printf( "...creating AL context: " );
			ALCcontext *context = alcCreateContext( device, NULL );
			if ( context ) {
				common->Printf( "succeeded\n" );
				common->Printf( "...making context current: " );
				if ( alcMakeContextCurrent( context ) == ALC_TRUE ) {
					common->Printf( "succeeded\n" );
					idStr::Copynz( deviceName[0], (const char *)alcGetString( device, ALC_DEVICE_SPECIFIER ), sizeof( deviceName[0] ) );
					idStr::Copynz( defaultDeviceName, (const char *)alcGetString( device, ALC_DEVICE_SPECIFIER ), 128 );
					if ( !idStr::Icmp( deviceName[0], "SoundBlaster Audigy" ) && !alIsExtensionPresent( ID_ALCHAR "EAX3.0" ) ) {
						idStr::Copynz( deviceName[0], "SB Live Audio", sizeof( deviceName[0] ) );
					}
					if ( !idStr::Icmp( defaultDeviceName, "SoundBlaster Audigy" ) && !alIsExtensionPresent( ID_ALCHAR "EAX3.0" ) ) {
						idStr::Copynz( defaultDeviceName, "SB Live Audio", 128 );
					}
				} else {
					common->Printf( "failed\n" );
				}
				alcDestroyContext( context );
			} else {
				common->Printf( "failed\n" );
			}
			alcCloseDevice( device );
		} else {
			common->Printf( "failed\n" );
		}
	}
	Sys_FreeOpenAL();

	return deviceName[Min( index, 7 )];
#endif
}

/*
===================
idSoundSystemLocal::GetDefaultDeviceName
===================
*/
const char *idSoundSystemLocal::GetDefaultDeviceName( void ) {
#if !ID_OPENAL
	return NULL;
#else
	if ( !idStr::Length( defaultDeviceName ) && Sys_LoadOpenAL() ) {
		common->Printf( "...checking for ALC_ENUMERATION_EXT: " );
		if ( alcIsExtensionPresent && alcIsExtensionPresent( NULL, (ALubyte *)"ALC_ENUMERATION_EXT" ) == ALC_TRUE ) {
			common->Printf( "succeeded\n" );

			// a list of names, each with its own terminator
			const char *list = (const char *)alcGetString( NULL, ALC_DEVICE_SPECIFIER );
			int pos = 0;
			for ( int i = 0; i < 6; i++ ) {
				idStr::Copynz( deviceName[i], &list[pos], sizeof( deviceName[i] ) );
				if ( list[pos] ) {
					pos += idStr::Length( &list[pos] ) + 1;
				}
			}
			idStr::Copynz( defaultDeviceName, (const char *)alcGetString( NULL, ALC_DEFAULT_DEVICE_SPECIFIER ), 128 );
		} else {
			common->Printf( "failed\n" );

			// without the extension there is only the device that opens by itself
			common->Printf( "...creating AL device: " );
			ALCdevice *device = alcOpenDevice( NULL );
			if ( device ) {
				common->Printf( "succeeded\n" );
				common->Printf( "...creating AL context: " );
				ALCcontext *context = alcCreateContext( device, NULL );
				if ( context ) {
					common->Printf( "succeeded\n" );
					common->Printf( "...making context current: " );
					if ( alcMakeContextCurrent( context ) == ALC_TRUE ) {
						common->Printf( "succeeded\n" );
						idStr::Copynz( deviceName[0], (const char *)alcGetString( device, ALC_DEVICE_SPECIFIER ), sizeof( deviceName[0] ) );
						idStr::Copynz( defaultDeviceName, (const char *)alcGetString( device, ALC_DEVICE_SPECIFIER ), 128 );
						if ( !idStr::Icmp( deviceName[0], "SoundBlaster Audigy" ) && !alIsExtensionPresent( ID_ALCHAR "EAX3.0" ) ) {
							idStr::Copynz( deviceName[0], "SB Live Audio", sizeof( deviceName[0] ) );
						}
						if ( !idStr::Icmp( defaultDeviceName, "SoundBlaster Audigy" ) && !alIsExtensionPresent( ID_ALCHAR "EAX3.0" ) ) {
							idStr::Copynz( defaultDeviceName, "SB Live Audio", 128 );
						}
					} else {
						common->Printf( "failed\n" );
					}
					alcDestroyContext( context );
				} else {
					common->Printf( "failed\n" );
				}
				alcCloseDevice( device );
			} else {
				common->Printf( "failed\n" );
			}
		}
		Sys_FreeOpenAL();
	}
	return defaultDeviceName;
#endif
}

// DECOMP: defined after GetDefaultDeviceName, and declared without a size in
// snd_local.h, so the inlined idStr::Length loop sees an incomplete array and
// keeps an index register as the binary does. Both arrays are in __data.
// DECOMP: deviceName and soundSystem come after it in the binary's data order
idSoundSystem	*soundSystem  = &soundSystemLocal;


/*
===================
idSoundSystemLocal::GetSubtitleList

HUMANHEAD: written from the Mac binary; subIndex is 1-based
===================
*/
soundSubtitleList_t *idSoundSystemLocal::GetSubtitleList( int subIndex ) {
	return &subtitleList[subIndex-1];
}
