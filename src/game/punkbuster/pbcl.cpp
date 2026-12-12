/*
===========================================================================

PunkBuster client glue (pbcl).

Written from the disassembly of the Mac PREY binary (functions 0x30e8 to
0x5d26). No PunkBuster source was used. The file name is UNVERIFIED; the
static initialiser is __GLOBAL__I__Z15PbClGameCommandPcS_, so
PbClGameCommand is the first global the unit defines that needs one.

Event numbers passed to the client library are kept as plain numbers: the
binary has no names for them.

===========================================================================
*/

#include "../idlib/precompiled.h"
#pragma hdrstop

#include "pbsdk.h"

/*
================
PbClCallbackOrder

UNVERIFIED reconstruction. In the binary the callbacks below PbClGameCommand
come before it, yet the unit's static initialiser is named after
PbClGameCommand, so it was the first global defined. GCC emits functions in
the order it first sees them, so something ahead of PbClGameCommand named the
callbacks without being compiled. This unused function does the same.
================
*/
extern "C" {
int PbTrapPreExecCmd( char *cmd );
void PbClientTrapConsole( char *msg, int len );
void PbClientConnecting( int status, char *pbmsg, int *len );
void md5Digest2text( MD5_CTX *ctx, char *text );
}	// extern "C"

static void PbClCallbackOrder( void ) {
	PbClGameMsg( NULL, 0 );
	PbClSendToServer( 0, NULL );
	PbClSendToAddrPort( NULL, 0, 0, NULL );
	PbTrapPreExecCmd( NULL );
	PbClientTrapConsole( NULL, 0 );
	PbClientConnecting( 0, NULL, NULL );
	md5Digest2text( NULL, NULL );
}

/*
================
PbClGameCommand
================
*/
int PbClGameCommand( char *cmd, char *arg ) {
	if ( pbsdk == NULL ) {
		return 0;
	}

	char *value = arg;
	while ( *value == ' ' ) {
		value++;
	}
	while ( *value != 0 && *value != ' ' ) {
		value++;
	}
	while ( *value == ' ' ) {
		value++;
	}

	if ( !idStr::Icmp( cmd, "set_cl_punkbuster" ) ) {
		if ( pbsdk->m_SetClPunkBuster != NULL ) {
			pbsdk->m_SetClPunkBuster( arg );
		}
	} else if ( !idStr::Icmp( cmd, "Cvar_Set" ) ) {
		if ( pbsdk->m_CvarSet != NULL ) {
			pbsdk->m_CvarSet( arg, value );
		}
	} else if ( !idStr::Icmp( cmd, "Cmd_Exec" ) ) {
		if ( pbsdk->m_ExecCmd != NULL ) {
			pbsdk->m_ExecCmd( arg );
		}
	}
	return 0;
}

/*
================
PbClGameMsg
================
*/
int PbClGameMsg( char *msg, int flags ) {
	if ( pbsdk == NULL || !( flags & 1 ) ) {
		return 0;
	}
	pbsdk->pb_Outf( 0xff00ffff, "%s: %s\n", pbsdk->cl.m_Name, msg );
	return 0;
}

/*
================
PbClSendToServer
================
*/
int PbClSendToServer( int datalen, char *data ) {
	if ( pbsdk != NULL && pbsdk->m_SendClPacket != NULL ) {
		pbsdk->m_SendClPacket( datalen, data );
	}
	return 0;
}

/*
================
PbClSendToAddrPort
================
*/
int PbClSendToAddrPort( char *addr, unsigned short port, int datalen, char *data ) {
	if ( pbsdk != NULL && pbsdk->m_SendUdpPacket != NULL ) {
		pbsdk->m_SendUdpPacket( addr, port, datalen, data, false );
	}
	return 0;
}

extern "C" {

/*
================
PbTrapPreExecCmd
================
*/
int PbTrapPreExecCmd( char *cmd ) {
	if ( pbsdk == NULL || pbsdk->cl.m_fn3a4 == NULL ) {
		return 0;
	}
	return ( ( int ( * )( stPbCl *, char * ) )pbsdk->cl.m_fn3a4 )( &pbsdk->cl, cmd );
}

/*
================
PbClientTrapConsole
================
*/
void PbClientTrapConsole( char *msg, int len ) {
	if ( pbsdk == NULL || pbsdk->cl.m_fn3a8 == NULL ) {
		return;
	}
	( ( void ( * )( stPbCl *, char *, int ) )pbsdk->cl.m_fn3a8 )( &pbsdk->cl, msg, len );
}

/*
================
PbClientConnecting
================
*/
void PbClientConnecting( int status, char *pbmsg, int *len ) {
	if ( pbsdk == NULL || pbsdk->cl.m_fn3a0 == NULL ) {
		return;
	}
	( ( void ( * )( stPbCl *, int, char *, int * ) )pbsdk->cl.m_fn3a0 )( &pbsdk->cl, status, pbmsg, len );
}

/*
================
md5Digest2text
================
*/
void md5Digest2text( MD5_CTX *ctx, char *text ) {
	sprintf( text, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		ctx->digest[0], ctx->digest[1], ctx->digest[2], ctx->digest[3],
		ctx->digest[4], ctx->digest[5], ctx->digest[6], ctx->digest[7],
		ctx->digest[8], ctx->digest[9], ctx->digest[10], ctx->digest[11],
		ctx->digest[12], ctx->digest[13], ctx->digest[14], ctx->digest[15] );
}

}	// extern "C"

extern "C" {

/*
================
PbSetGuid
================
*/
char *PbSetGuid( char *nums, int len ) {
	if ( pbsdk == NULL ) {
		return "";
	}

	MD5_CTX ctx;
	MD5Init( &ctx, 0xb684a3 );
	MD5Update( &ctx, ( unsigned char * )nums, len );
	MD5Final( &ctx );
	sprintf( pbsdk->cl.m_Guid, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		ctx.digest[0], ctx.digest[1], ctx.digest[2], ctx.digest[3],
		ctx.digest[4], ctx.digest[5], ctx.digest[6], ctx.digest[7],
		ctx.digest[8], ctx.digest[9], ctx.digest[10], ctx.digest[11],
		ctx.digest[12], ctx.digest[13], ctx.digest[14], ctx.digest[15] );

	MD5Init( &ctx, 0x51a56 );
	MD5Update( &ctx, ( unsigned char * )pbsdk->cl.m_Guid, strlen( pbsdk->cl.m_Guid ) );
	MD5Final( &ctx );
	sprintf( pbsdk->cl.m_Guid, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		ctx.digest[0], ctx.digest[1], ctx.digest[2], ctx.digest[3],
		ctx.digest[4], ctx.digest[5], ctx.digest[6], ctx.digest[7],
		ctx.digest[8], ctx.digest[9], ctx.digest[10], ctx.digest[11],
		ctx.digest[12], ctx.digest[13], ctx.digest[14], ctx.digest[15] );

	return pbsdk->cl.m_Guid;
}

/*
================
DisablePbCl
================
*/
void DisablePbCl( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->cl.AddEvent( 0x76, 0, NULL );
}

}	// extern "C"

/*
================
pbstristr

Case-insensitive strstr; an empty needle matches the start.
================
*/
static char *pbstristr( char *s, char *sub ) {
	char lc[2] = "x";
	char uc[2] = "X";

	if ( s == NULL ) {
		return NULL;
	}
	if ( *sub == 0 ) {
		return s;
	}
	int len = strlen( sub );
	lc[0] = tolower( *sub );
	char *found = NULL;
	char *p = s;
	while ( found == NULL ) {
		char *t = strstr( p, lc );
		if ( t == NULL ) {
			break;
		}
		found = idStr::Icmpn( t, sub, len ) ? NULL : t;
		p = t + 1;
	}
	uc[0] = toupper( *sub );
	if ( uc[0] != lc[0] ) {
		for ( ;; ) {
			char *t = strstr( s, uc );
			if ( t == NULL ) {
				break;
			}
			if ( !idStr::Icmpn( t, sub, len ) ) {
				return t;
			}
			s = t + 1;
		}
	}
	return found;
}

/*
================
pbitoa
================
*/
static void pbitoa( int val, char *str ) {
	char buf[35];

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
PbClGameQuery
================
*/
char *PbClGameQuery( int queryType, char *query ) {
	char *name, *str, *reset, *result;
	int flags;

	if ( pbsdk == NULL || query == NULL ) {
		return NULL;
	}
	query[255] = 0;

	char *arg = query;
	while ( *arg != 0 && *arg != ' ' ) {
		arg++;
	}
	while ( *arg == ' ' ) {
		arg++;
	}

	switch ( queryType ) {
		case 0x67:
		case 0x68:
			result = pbsdk->m_GetCvarValue != NULL ? pbsdk->m_GetCvarValue( query, 0 ) : "";
			strncpy( query, result, 255 );
			return NULL;
		case 0x69:
			result = pbsdk->m_GetServerAddr != NULL ? pbsdk->m_GetServerAddr() : "";
			strncpy( query, result, 255 );
			return NULL;
		case 0x6a: {
			int maxKeys = pbsdk->m_GetMaxKeys != NULL ? pbsdk->m_GetMaxKeys() : 0;
			for ( int i = atoi( query ); i < maxKeys; i++ ) {
				char *binding = pbsdk->m_GetKeyBinding != NULL ? pbsdk->m_GetKeyBinding( i ) : "";
				if ( pbstristr( binding, arg ) != NULL ) {
					pbitoa( i, query );
					return NULL;
				}
			}
			pbitoa( -1, query );
			return NULL;
		}
		case 0x6b: {
			int key = atoi( query );
			result = pbsdk->m_GetKeyBinding != NULL ? pbsdk->m_GetKeyBinding( key ) : "";
			strncpy( query, result, 255 );
			return NULL;
		}
		case 0x6c: {
			int key = atoi( query );
			result = pbsdk->m_GetKeyName != NULL ? pbsdk->m_GetKeyName( key ) : "";
			strncpy( query, result, 255 );
			return NULL;
		}
		case 0x6d:
			if ( *query == 0 ) {
				return NULL;
			}
			for ( ;; ) {
				if ( pbsdk->m_CvarWalk == NULL || !pbsdk->m_CvarWalk( &name, &str, &flags, &reset ) ) {
					*query = 0;
					return NULL;
				}
				if ( name != NULL && str != NULL && *name != 0 && *str != 0 && pbstristr( str, query ) != NULL ) {
					strncpy( query, name, 255 );
					return NULL;
				}
			}
		case 0x6e:
			if ( pbsdk->m_CvarWalk == NULL || !pbsdk->m_CvarWalk( &name, &str, &flags, &reset ) ) {
				return NULL;
			}
			name = name != NULL ? name : "";
			pbitoa( flags, query );
			return name;
		case 0x6f:
			if ( pbsdk->m_CvarWalk == NULL || !pbsdk->m_CvarWalk( &name, &str, &flags, &reset ) ) {
				return NULL;
			}
			if ( name == NULL || str == NULL || reset == NULL ) {
				name = str = reset = "";
			}
			if ( !idStr::Cmp( str, reset ) ) {
				*query = 0;
			} else {
				strncpy( query + 1, reset, 253 );
				query[0] = '"';
				strcat( query, "\"" );
			}
			return name;
		case 0x70:
			strncpy( query, pbsdk->sv.m_ExeName, 255 );
			return NULL;
		case 0x71:
			if ( pbsdk->m_DllHandle == NULL ) {
				return NULL;
			}
			return ( ( char * ( * )( char * ) )pbsdk->m_DllHandle )( query );
		case 0x73:
			if ( pbsdk->m_CvarValidate != NULL ) {
				return ( ( char * ( * )( char * ) )pbsdk->m_CvarValidate )( query );
			}
			*query = 0;
			return query;
		default:
			*query = 0;
			break;
	}
	return NULL;
}

extern "C" {

/*
================
pbClientInit

Shared by PbClientProcessEvents and PbClientInitialize. The binary has the
body inlined into both and PbClientInitialize emitted after
PbClientProcessEvents, so neither calls the other. Name UNVERIFIED.
================
*/
static void pbClientInit( char *exeName ) {
	pbsdk->sv.m_ExeName = exeName;
	pbsdk->cl.m_sv = &pbsdk->sv;
	if ( pbsdk->sv.m_GameCommand == NULL ) {
		PbServerInitialize();
	}

	stPbCl *cl = &pbsdk->cl;
	cl->m_GameCommand = PbClGameCommand;
	cl->m_GameQuery = PbClGameQuery;
	cl->m_GameMsg = PbClGameMsg;
	cl->m_SendToServer = PbClSendToServer;
	cl->m_SendToAddrPort = PbClSendToAddrPort;

	if ( pbsdk->m_getBasePath != NULL ) {
		pbsdk->m_getBasePath( pbsdk->cl.m_BasePath, 255 );
	} else {
		pbsdk->cl.m_BasePath[0] = 0;
	}
	if ( pbsdk->m_getHomePath != NULL ) {
		pbsdk->m_getHomePath( pbsdk->cl.m_HomePath, 255 );
	} else {
		pbsdk->cl.m_HomePath[0] = 0;
	}

	if ( pbsdk != NULL ) {
		pbsdk->cl.AddEvent( 16, 0, "" );
	}

	if ( pbsdk->cl.m_hDll == NULL && pbsdk->m_SetClPunkBuster != NULL ) {
		pbsdk->m_SetClPunkBuster( "0" );
	}
}

/*
================
PbClientProcessEvents
================
*/
void PbClientProcessEvents( void ) {
	static int inited = 0;

	if ( pbsdk == NULL ) {
		return;
	}
	if ( !inited ) {
		inited = 1;
		pbClientInit( NULL );
	}
	pbsdk->cl.ProcessEvents( 0 );
}

/*
================
PbClientInitialize
================
*/
void PbClientInitialize( char *exeName ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbClientInit( exeName );
}

/*
================
PbClAddEvent
================
*/
void PbClAddEvent( int event, int datalen, char *data ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->cl.AddEvent( event, datalen, data );
}

/*
================
PbClientForceProcess
================
*/
void PbClientForceProcess( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->cl.ProcessEvents( -1 );
}

/*
================
PbClientCompleteCommand
================
*/
void PbClientCompleteCommand( char *buf, int buflen ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->cl.AddEvent( 0x33, buflen, buf );
}

/*
================
isPbClEnabled
================
*/
int isPbClEnabled( void ) {
	if ( pbsdk == NULL ) {
		return 0;
	}
	return pbsdk->cl.AddEvent( 0x71, 0, NULL );
}

/*
================
getPbGuidAge
================
*/
int getPbGuidAge( void ) {
	if ( !isPbClEnabled() ) {
		return -2;
	}
	return pbsdk->cl.AddEvent( 0x77, 0, NULL );
}

/*
================
EnablePbCl
================
*/
void EnablePbCl( void ) {
	if ( pbsdk == NULL ) {
		return;
	}
	pbsdk->cl.AddEvent( 0x75, 0, NULL );
}

}	// extern "C"
