/*
===========================================================================

PunkBuster server glue (pbsv).

Written from the disassembly of the Mac PREY binary (functions 0x8040 to
0xa6d8). No PunkBuster source was used. The file name is UNVERIFIED; the
static initialiser is __GLOBAL__I_PbSvAddEvent, so PbSvAddEvent is the first
public function defined here.

PbPassConnectString, PbAuthClient and PbCaptureConsoleOutput belong to this
unit: the compiler's scratch-register state carries from them into
PbSvGameQuery, which only happens inside one compilation.

Event numbers passed to the server library are kept as plain numbers: the
binary has no names for them.

DECOMP-TODO: PbSvCallbackOrder is a stand-in. It makes the compiler emit the
functions in the binary's order; the original source got that order some
other way. PbSvAddEvent and PbServerInitialize are still emitted swapped.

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
stPbSv::needfile

Copies one PunkBuster module from the install's pb directory when the home
copy is missing.  Name UNVERIFIED; the binary has it inlined three times.
================
*/
inline void stPbSv::needfile( char *path, char *from, char *dir, char *base, char *name ) {
	FILE *f;
	strcpy( path, dir );
	strcat( path, name );
	f = fopen( path, "rb" );
	if ( f != NULL ) {
		fclose( f );
	} else {
		strcpy( from, base );
		strcat( from, name );
		copyfile( path, from );
	}
}

/*
================
stPbSv::makefn
================
*/
inline char *stPbSv::makefn( char *buf, char *fn ) {
	if ( m_PbDir[0] == 0 ) {
		strncpy( m_PbDir, m_HomePath, 255 );
		m_PbDir[255] = 0;
		if ( m_PbDir[0] == 0 ) {
			getcwd( m_PbDir, 251 );
		}
		if ( m_PbDir[0] != 0 && m_PbDir[strlen( m_PbDir ) - 1] != '/' ) {
			strcat( m_PbDir, "/" );
		}
		strcat( m_PbDir, "pb/" );

		char base[259];
		strncpy( base, m_BasePath, 255 );
		base[255] = 0;
		if ( base[0] == 0 ) {
			getcwd( base, 251 );
		}
		if ( base[0] != 0 && base[strlen( base ) - 1] != '/' ) {
			strcat( base, "/" );
		}
		strcat( base, "pb/" );

		if ( idStr::Icmp( base, m_PbDir ) && base[0] != 0 && m_PbDir[0] != 0 ) {
			char dst[511], src[511];
			mkdir( m_PbDir, 0777 );
			needfile( dst, src, m_PbDir, base, "pbsv.mac" );
			needfile( dst, src, m_PbDir, base, "pbcl.mac" );
			needfile( src, dst, m_PbDir, base, "pbag.mac" );
		}
	}
	strcpy( buf, m_PbDir );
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
	unsigned int v = val;
	int i = 34;
	buf[34] = 0;
	if ( val < 0 ) {
		v = -val;
	}
	while ( v != 0 ) {
		unsigned int d = v % 10;
		buf[--i] = d < 10 ? '0' + d : 'a' + d - 10;
		v = v / 10;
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

extern "C" {

void	PbClientTrapConsole( char *msg, int len );

void PbPassConnectString( char *fromAddr, char *connectString ) {
	if ( pbsdk == NULL || pbsdk->sv.m_PassConnectString == NULL ) {
		return;
	}
	pbsdk->sv.m_PassConnectString( &pbsdk->sv, fromAddr, connectString );
}

// DECOMP-TODO: the binary keeps the buffer, the cursor and the next byte in
// esi/edi/ebx (three saved registers, 0x150 frame); this compiles to two.
// The binary also puts the first early return inline and the upper-case
// conversion out of line; nested or combined checks do not reproduce that.
int PbAuthClient( char *fromAddr, int cl_pb, char *cl_guid ) {
	if ( pbsdk == NULL ) {
		return 0;
	}
	if ( pbsdk->sv.m_AuthClient == NULL ) {
		return 0;
	}

	char hash[33];
	memset( hash, 0, sizeof( hash ) );
	strncpy( hash, cl_guid, 32 );
	for ( int i = 0; hash[i]; i++ ) {
		int c = ( unsigned char )hash[i];
		if ( ( c >= 'A' && c <= 'Z' ) || ( c >= 0xc0 && c <= 0xdf ) ) {
			hash[i] = c + 32;
		}
	}

	MD5_CTX ctx;
	MD5Init( &ctx, 0x12063 );
	MD5Update( &ctx, ( unsigned char * )hash, 32 );
	MD5Final( &ctx );
	sprintf( hash, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		ctx.digest[0], ctx.digest[1], ctx.digest[2], ctx.digest[3], ctx.digest[4], ctx.digest[5], ctx.digest[6], ctx.digest[7],
		ctx.digest[8], ctx.digest[9], ctx.digest[10], ctx.digest[11], ctx.digest[12], ctx.digest[13], ctx.digest[14], ctx.digest[15] );

	MD5_CTX ctx2;
	MD5Init( &ctx2, 0x11c85 );
	MD5Update( &ctx2, ( unsigned char * )hash, 32 );
	MD5Final( &ctx2 );
	sprintf( hash, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		ctx2.digest[0], ctx2.digest[1], ctx2.digest[2], ctx2.digest[3], ctx2.digest[4], ctx2.digest[5], ctx2.digest[6], ctx2.digest[7],
		ctx2.digest[8], ctx2.digest[9], ctx2.digest[10], ctx2.digest[11], ctx2.digest[12], ctx2.digest[13], ctx2.digest[14], ctx2.digest[15] );

	return pbsdk->sv.m_AuthClient( &pbsdk->sv, fromAddr, cl_pb, hash );
}

void PbCaptureConsoleOutput( char *msg, int len ) {
	if ( pbsdk == NULL ) {
		return;
	}
	PbClientTrapConsole( msg, len );
	if ( pbsdk->sv.m_CaptureConsoleOutput != NULL ) {
		pbsdk->sv.m_CaptureConsoleOutput( &pbsdk->sv, msg, len );
	}
	char *buf = pbsdk->sv.m_ConsoleCapture;
	if ( buf == NULL ) {
		return;
	}
	int bufLen = strlen( buf );
	if ( bufLen + ( int )strlen( msg ) < pbsdk->sv.m_ConsoleCaptureMax ) {
		strcpy( buf + bufLen, msg );
	}
}

}	// extern "C"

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
			pbitoa( PbSdkGetMaxClients(), query );
			return NULL;
		case 0x66: {
			int index = atoi( query );
			if ( !PbSdkGetClientInfo( index, ( stPbClientInfo * )query ) ) {
				return "PB Error: Query Failed";
			}
			return NULL;
		}
		case 0x67:
			result = PbSdkGetCvarValue( query, 1 );
			strncpy( query, result, 255 );
			return NULL;
		case 0x72: {
			int index = atoi( query );
			if ( !PbSdkGetClientStats( index, query ) ) {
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
	if ( pbsdk != NULL ) {
		PbSdkSendUdpPacket( addr, port, datalen, data, true );
	}
	return 0;
}

extern "C" {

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
		PbSdkSetSvPunkBuster( arg );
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
			PbSdkForceTeam( clientIndex, teamNum );
		} else {
			int notPb = idStr::Icmpn( arg, "pb_", 3 );
			PbSdkExecCmd( arg );
			if ( !notPb ) {
				PbServerForceProcess();
			}
		}
	} else {
		char *value = arg;
		while ( *value == ' ' ) {
			value++;
		}
		while ( *value != 0 && *value != ' ' ) {
			value++;
		}
		char *end = value;
		while ( *value == ' ' ) {
			value++;
		}
		if ( !idStr::Icmp( cmd, "DropClient" ) ) {
			int clientIndex = atoi( arg );
			PbSdkDropClient( clientIndex, value );
		} else if ( !idStr::Icmp( cmd, "Cvar_Set" ) ) {
			char c = *end;
			*end = 0;
			PbSdkCvarSet( arg, value );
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

	PbSdkGetBasePath( pbsdk->sv.m_BasePath, 255 );
	PbSdkGetHomePath( pbsdk->sv.m_HomePath, 255 );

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

}	// extern "C"
