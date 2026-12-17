/*
 * SecuROM for Mac: timing, from UpTime in nanoseconds.
 * Decompiled from the __OINK bundle; names from its symbol table.
 */
#include "securom.h"

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

int initClockFramework( void )
{
	return 1;
}

int clock_counter( UInt64 *counter )
{
	Nanoseconds ns;

	ns = AbsoluteToNanoseconds( UpTime() );
	memcpy( counter, &ns, sizeof( ns ) );
	return 1;
}

float clock_ms( UInt64 start, UInt64 end, UInt64 freq )
{
	return ( end - start ) / 1000000.0;
}
