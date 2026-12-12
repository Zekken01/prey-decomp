/*
===========================================================================

PunkBuster server glue (pbsv).

Written from the disassembly of the Mac PREY binary (functions 0x8390 to
0xa6d8). No PunkBuster source was used. The file name is UNVERIFIED; the
static initialiser is __GLOBAL__I_PbSvAddEvent.

Event numbers passed to the server library are kept as plain numbers: the
binary has no names for them.

DECOMP-TODO: most remaining differences here and in pbcl.cpp are register
choices only. GCC emits the C-linkage functions here in an order set by its
inlining clones (EnablePbSv, isPbSvEnabled and PbServerCompleteCommand come
out right after PbSvSendToAddrPort), while the binary has them in source
order. Register choice follows compile order, so fixing the order should
fix most of the rest.

===========================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "pbsdk.h"

/*
================
stPbSv::copyfile

Copies a file from the install's pb directory into the home one when the
home copy is missing.
================
*/
inline void stPbSv::copyfile( char *dst, char *src ) {
	FILE *in = fopen( src, "rb" );
	if ( in == NULL ) {
		return;
	}
	FILE *out = fopen( dst, "wb" );
	if ( out != NULL ) {
		fseek( in, 0, SEEK_END );
		int len = ftell( in );
		if ( len > 0 ) {
			char *data = new char[len];
			if ( data != NULL ) {
				fseek( in, 0, SEEK_SET );
				fwrite( data, 1, fread( data, 1, len, in ), out );
				delete data;
			}
		}
		fclose( out );
	}
	fclose( in );
}
/*
================
stPbSv::makefn
================
*/
inline char *stPbSv::makefn( char *buf, char *fn ) {
	char *dir = m_PbDir;
	if ( m_PbDir[0] == 0 ) {
		strncpy( dir, m_HomePath, 255 );
		m_PbDir[255] = 0;
		if ( m_PbDir[0] == 0 ) {
			getcwd( dir, 251 );
		}
		if ( m_PbDir[0] != 0 && m_PbDir[strlen( dir ) - 1] != '/' ) {
			strcat( dir, "/" );
		}
		strcat( dir, "pb/" );

		char base[256];
		strncpy( base, m_BasePath, 255 );
		base[255] = 0;
		if ( base[0] == 0 ) {
			getcwd( base, 251 );
		}
		if ( base[0] != 0 && base[strlen( base ) - 1] != '/' ) {
			strcat( base, "/" );
		}
		strcat( base, "pb/" );

		if ( idStr::Icmp( base, dir ) && base[0] != 0 && m_PbDir[0] != 0 ) {
			char dst[511], src[511];
			FILE *f;
			mkdir( dir, 0777 );
			strcpy( dst, dir );
			strcat( dst, "pbsv.mac" );
			f = fopen( dst, "rb" );
			if ( f != NULL ) {
				fclose( f );
			} else {
				strcpy( src, base );
				strcat( src, "pbsv.mac" );
				copyfile( dst, src );
			}
			strcpy( dst, dir );
			strcat( dst, "pbcl.mac" );
			f = fopen( dst, "rb" );
			if ( f != NULL ) {
				fclose( f );
			} else {
				strcpy( src, base );
				strcat( src, "pbcl.mac" );
				copyfile( dst, src );
			}
			strcpy( src, dir );
			strcat( src, "pbag.mac" );
			f = fopen( src, "rb" );
			if ( f != NULL ) {
				fclose( f );
			} else {
				strcpy( dst, base );
				strcat( dst, "pbag.mac" );
				copyfile( src, dst );
			}
		}
	}
	strcpy( buf, dir );
	strcat( buf, fn );
	return buf;
}

/*
================
pbitoa
================
*/
static void pbitoa( int val, char *str ) {
	char buf[35];

	if ( str == NULL ) {
		return;
	}
	strcpy( str, "0" );
	if ( val == 0 ) {
		return;
	}
	int i = 34;
	buf[34] = 0;
	int v = val < 0 ? -val : val;
	while ( v != 0 ) {
		unsigned int d = ( unsigned int )v % 10;
		buf[--i] = d < 10 ? '0' + d : 'a' + d - 10;
		v = ( unsigned int )v / 10;
	}
	if ( val < 0 ) {
		buf[--i] = '-';
	}
	strcpy( str, &buf[i] );
}

/*
================
PbSvCallbackOrder

UNVERIFIED reconstruction. The unit's static initialiser is named after
PbSvAddEvent, so it was the first global defined, but the functions below
are emitted ahead of it. GCC emits functions in the order it first sees
them; this unused function names them first, as pbcl's does.
================
*/
char *PbSvGameQuery( int queryType, char *query );
int PbSvGameMsg( char *msg, int flags );
int PbSvSendToClient( int datalen, char *data, int index );
int PbSvSendToAddrPort( char *addr, unsigned short port, int datalen, char *data );
int PbSvGameCommand( char *cmd, char *arg );
extern "C" {
void DisablePbSv( void );
void PbServerProcessEvents( void );
void PbServerInitialize( void );
}	// extern "C"

static void PbSvCallbackOrder( void ) {
	PbSvGameQuery( 0, NULL );
	PbSvGameMsg( NULL, 0 );
	PbSvSendToClient( 0, NULL, 0 );
	PbSvSendToAddrPort( NULL, 0, 0, NULL );
	DisablePbSv();
	PbServerProcessEvents();
	PbSvGameCommand( NULL, NULL );
	PbServerInitialize();
}

extern "C" {

/*
================
PbSvAddEvent
================
*/
void PbSvAddEvent( int event, int clientIndex, int datalen, char *data ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->sv.AddEvent( event, clientIndex, datalen, data );
}

}	// extern "C"

/*
================
PbSvGameQuery
================
*/
char *PbSvGameQuery( int queryType, char *query ) {
	char *result;

	if ( pbsdk == NULL ) {
		return NULL;
	}
	query[255] = 0;

	switch ( queryType ) {
		case 0x65:
			pbitoa( pbsdk->m_GetMaxClients != NULL ? pbsdk->m_GetMaxClients() : 0, query );
			return NULL;
		case 0x66: {
			int index = atoi( query );
			if ( pbsdk->m_GetClientInfo == NULL || !pbsdk->m_GetClientInfo( index, ( stPbClientInfo * )query ) ) {
				return "PB Error: Query Failed";
			}
			return NULL;
		}
		case 0x67:
			result = pbsdk->m_GetCvarValue != NULL ? pbsdk->m_GetCvarValue( query, 1 ) : "";
			strncpy( query, result, 255 );
			return NULL;
		case 0x72: {
			int index = atoi( query );
			if ( pbsdk->m_GetClientStats == NULL || !pbsdk->m_GetClientStats( index, query ) ) {
				return "PB Error: Query Failed";
			}
			return NULL;
		}
	}
	return NULL;
}

/*
================
PbSvGameMsg
================
*/
int PbSvGameMsg( char *msg, int flags ) {
	if ( pbsdk == NULL || !( flags & 1 ) ) {
		return 0;
	}
	pbsdk->pb_Outf( 0xffffff00, "%s: %s\n", pbsdk->sv.m_Name, msg );
	return 0;
}

/*
================
PbSvSendToClient
================
*/
int PbSvSendToClient( int datalen, char *data, int index ) {
	if ( pbsdk != NULL && pbsdk->m_SendSvPacket != NULL ) {
		pbsdk->m_SendSvPacket( datalen, data, index );
	}
	return 0;
}

/*
================
PbSvSendToAddrPort
================
*/
int PbSvSendToAddrPort( char *addr, unsigned short port, int datalen, char *data ) {
	if ( pbsdk != NULL && pbsdk->m_SendUdpPacket != NULL ) {
		pbsdk->m_SendUdpPacket( addr, port, datalen, data, true );
	}
	return 0;
}

extern "C" {

/*
================
DisablePbSv
================
*/
void DisablePbSv( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->sv.AddEvent( 0x76, -1, 0, NULL );
}

/*
================
PbServerProcessEvents
================
*/
void PbServerProcessEvents( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	PbServerInitialize();
	pbsdk->sv.ProcessEvents( 0 );
}

void PbServerForceProcess( void );

}	// extern "C"

/*
================
PbSvGameCommand
================
*/
int PbSvGameCommand( char *cmd, char *arg ) {
	if ( pbsdk == NULL ) {
		return 0;
	}

	if ( !idStr::Icmp( cmd, "set_sv_punkbuster" ) ) {
		if ( pbsdk->m_SetSvPunkBuster != NULL ) {
			pbsdk->m_SetSvPunkBuster( arg );
		}
	} else if ( !idStr::Icmp( cmd, "ConCapBufLen" ) ) {
		pbsdk->sv.m_ConsoleCaptureMax = ( int )arg;
	} else if ( !idStr::Icmp( cmd, "ConCapBuf" ) ) {
		pbsdk->sv.m_ConsoleCapture = arg;
	} else if ( !idStr::Icmp( cmd, "Cmd_Exec" ) ) {
		if ( !idStr::Icmpn( arg, "Cmd_ForceTeam", 13 ) ) {
			char *p = arg;
			while ( *p != 0 && *p != ' ' ) {
				p++;
			}
			*p = 0;
			char *index = p + 1;
			while ( *index == ' ' ) {
				index++;
			}
			char *team = index;
			while ( *team != 0 && *team != ' ' ) {
				team++;
			}
			int clientIndex = atoi( index );
			int teamNum = atoi( team );
			if ( pbsdk->m_ForceTeam != NULL ) {
				pbsdk->m_ForceTeam( clientIndex, teamNum );
			}
		} else {
			int notPb = idStr::Icmpn( arg, "pb_", 3 );
			if ( pbsdk->m_ExecCmd != NULL ) {
				pbsdk->m_ExecCmd( arg );
			}
			if ( !notPb ) {
				PbServerForceProcess();
			}
		}
	} else {
		char *end = arg;
		while ( *end == ' ' ) {
			end++;
		}
		while ( *end != 0 && *end != ' ' ) {
			end++;
		}
		char *value = end;
		while ( *value == ' ' ) {
			value++;
		}
		if ( !idStr::Icmp( cmd, "DropClient" ) ) {
			int clientIndex = atoi( arg );
			if ( pbsdk->m_DropClient != NULL ) {
				pbsdk->m_DropClient( clientIndex, value );
			}
		} else if ( !idStr::Icmp( cmd, "Cvar_Set" ) ) {
			char c = *end;
			*end = 0;
			if ( pbsdk->m_CvarSet != NULL ) {
				pbsdk->m_CvarSet( arg, value );
			}
			*end = c;
		}
	}
	return 0;
}

extern "C" {

/*
================
PbServerInitialize
================
*/
void PbServerInitialize( void ) {
	static int inited = 0;

	if ( inited || pbsdk == NULL ) {
		return;
	}
	inited = 1;

	stPbSv *sv = &pbsdk->sv;
	sv->m_PassConnectString = NULL;
	sv->m_AuthClient = NULL;
	sv->m_CaptureConsoleOutput = NULL;
	sv->m_GameCommand = PbSvGameCommand;
	sv->m_GameQuery = PbSvGameQuery;
	sv->m_GameMsg = PbSvGameMsg;
	sv->m_SendToClient = PbSvSendToClient;
	sv->m_SendToAddrPort = PbSvSendToAddrPort;

	if ( pbsdk->m_getBasePath != NULL ) {
		pbsdk->m_getBasePath( pbsdk->sv.m_BasePath, 255 );
	} else {
		pbsdk->sv.m_BasePath[0] = 0;
	}
	if ( pbsdk->m_getHomePath != NULL ) {
		pbsdk->m_getHomePath( pbsdk->sv.m_HomePath, 255 );
	} else {
		pbsdk->sv.m_HomePath[0] = 0;
	}

	if ( pbsdk != NULL ) {
		pbsdk->sv.AddEvent( 16, -1, 0, "" );
	}

	if ( pbsdk->sv.m_AddEvent == NULL && pbsdk->m_SetSvPunkBuster != NULL ) {
		pbsdk->m_SetSvPunkBuster( "0" );
	}
}

/*
================
PbServerForceProcess
================
*/
void PbServerForceProcess( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->sv.ProcessEvents( -1 );
}

/*
================
PbServerCompleteCommand
================
*/
void PbServerCompleteCommand( char *buf, int buflen ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->sv.AddEvent( 0x33, -1, buflen, buf );
}

/*
================
isPbSvEnabled
================
*/
int isPbSvEnabled( void ) {
	if ( pbsdk == NULL ) {
		return 0;
	}
	return pbsdk->sv.AddEvent( 0x71, -1, 0, NULL );
}

/*
================
EnablePbSv
================
*/
void EnablePbSv( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->sv.AddEvent( 0x75, -1, 0, NULL );
}

}	// extern "C"
