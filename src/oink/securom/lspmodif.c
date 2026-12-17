/*
 * SecuROM for Mac: small helpers next to the disc-layout code (lspcalc.c),
 * and the Windows-only globals secunda.c still refers to.
 * Decompiled from the __OINK bundle; names from its symbol table where it has
 * them (the locals and the parameter struct are ours).
 */
#include "securom.h"

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

float sqr( float x )
{
	return x * x;
}

void GetLocalTimeDirect( void )
{
}

int GetVersionDirect( void )
{
	return 1;
}

CFStringRef enc2cfstrNew( const char *enc )
{
	return CFStringCreateWithCString( 0, enc2strNew( enc ), 0 );
}

void printBinData( int *data )
{
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
	ignore( "te" );
}

/* Left over from the Windows code: ASPI and NT flags, and the last
   values the line-speed modification table produced. */
char bASPI = 0;
char bWindowsNT = 0;
short last_val[13] = { 0x42 };
