/*
===========================================================================

PunkBuster SDK glue: server-side entry points the engine calls.

Reconstructed from the Mac PREY binary. These three functions reach pbsdk
through a non-lazy pointer, so they are not in the unit that defines it,
and their unit has no static initialiser. The file name is UNVERIFIED.

===========================================================================
*/

#include "pbsdk.h"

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
