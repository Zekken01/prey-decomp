/* pstring.c: Pascal string helpers from SecuROM's Mac sources
   (/Volumes/Projects/Projekte/subversion/mixer/src/pstring/). Built with -g;
   names, types and line numbers come from the bundle's stabs. */
#include <stdlib.h>
#include <string.h>

char *pascal2cstring( unsigned char *c ) {
	char *str;
	int len;
	len = (char)c[0];
	str = malloc( len + 1 );
	memset( str, 0, len + 1 );
	strncpy( str, (char *)&c[1], len );
	return str;
}


unsigned char *cstring2pascal( char *c ) {
	char *str;

	str = malloc( strlen( c ) + 1 );
	str[0] = strlen( c );
	memcpy( str + 1, c, strlen( c ) );
	return (unsigned char *)str;
}
