/*
===========================================================================

PunkBuster client callbacks (pbcl glue).

Written from the disassembly of the Mac PREY binary (functions 0x30e8 to
0x32f0). No PunkBuster source was used. The file name is UNVERIFIED.

These functions sit in their own unit in the binary: the next unit's
static initialiser is named after PbClGameCommand, its first global, and
this one has none, so it was built without the engine's precompiled header.

===========================================================================
*/

#include <stdio.h>
#include "pbsdk.h"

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
