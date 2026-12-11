/*
===========================================================================

PunkBuster SDK glue: seeded MD5 (its own translation unit).

Reconstructed from the Mac PREY binary. The MD5 functions sit between the
pbcl and pbsdk units in the binary, and the pbsdk unit's static
initialiser is named after PbSdkInstance, so MD5 is not part of pbsdk.cpp.
The file name is UNVERIFIED.

===========================================================================
*/

#include "pbsdk.h"

/*
================================================================================

MD5 message digest

The PunkBuster glue carries its own MD5 with a seeded starting state
(MD5Init's second argument). Layout of MD5_CTX is fixed by md5Digest2text,
which reads the digest at offset 0x58.

================================================================================
*/

static unsigned char PADDING[ 64 ] = { 0x80 };

#define F( x, y, z )	( ( ( x ) & ( y ) ) | ( ( ~x ) & ( z ) ) )
#define G( x, y, z )	( ( ( x ) & ( z ) ) | ( ( y ) & ( ~z ) ) )
#define H( x, y, z )	( ( x ) ^ ( y ) ^ ( z ) )
#define I( x, y, z )	( ( y ) ^ ( ( x ) | ( ~z ) ) )

#define ROTATE_LEFT( x, n )	( ( ( x ) << ( n ) ) | ( ( x ) >> ( 32 - ( n ) ) ) )

#define FF( a, b, c, d, x, s, ac ) { ( a ) += F( ( b ), ( c ), ( d ) ) + ( x ) + ( UINT4 )( ac ); ( a ) = ROTATE_LEFT( ( a ), ( s ) ); ( a ) += ( b ); }
#define GG( a, b, c, d, x, s, ac ) { ( a ) += G( ( b ), ( c ), ( d ) ) + ( x ) + ( UINT4 )( ac ); ( a ) = ROTATE_LEFT( ( a ), ( s ) ); ( a ) += ( b ); }
#define HH( a, b, c, d, x, s, ac ) { ( a ) += H( ( b ), ( c ), ( d ) ) + ( x ) + ( UINT4 )( ac ); ( a ) = ROTATE_LEFT( ( a ), ( s ) ); ( a ) += ( b ); }
#define II( a, b, c, d, x, s, ac ) { ( a ) += I( ( b ), ( c ), ( d ) ) + ( x ) + ( UINT4 )( ac ); ( a ) = ROTATE_LEFT( ( a ), ( s ) ); ( a ) += ( b ); }

#define S11 7
#define S12 12
#define S13 17
#define S14 22
#define S21 5
#define S22 9
#define S23 14
#define S24 20
#define S31 4
#define S32 11
#define S33 16
#define S34 23
#define S41 6
#define S42 10
#define S43 15
#define S44 21

static void Transform( UINT4 *buf, UINT4 *in ) {
	UINT4 a = buf[0], b = buf[1], c = buf[2], d = buf[3];

	FF( a, b, c, d, in[ 0], S11, 0xd76aa478UL );
	FF( d, a, b, c, in[ 1], S12, 0xe8c7b756UL );
	FF( c, d, a, b, in[ 2], S13, 0x242070dbUL );
	FF( b, c, d, a, in[ 3], S14, 0xc1bdceeeUL );
	FF( a, b, c, d, in[ 4], S11, 0xf57c0fafUL );
	FF( d, a, b, c, in[ 5], S12, 0x4787c62aUL );
	FF( c, d, a, b, in[ 6], S13, 0xa8304613UL );
	FF( b, c, d, a, in[ 7], S14, 0xfd469501UL );
	FF( a, b, c, d, in[ 8], S11, 0x698098d8UL );
	FF( d, a, b, c, in[ 9], S12, 0x8b44f7afUL );
	FF( c, d, a, b, in[10], S13, 0xffff5bb1UL );
	FF( b, c, d, a, in[11], S14, 0x895cd7beUL );
	FF( a, b, c, d, in[12], S11, 0x6b901122UL );
	FF( d, a, b, c, in[13], S12, 0xfd987193UL );
	FF( c, d, a, b, in[14], S13, 0xa679438eUL );
	FF( b, c, d, a, in[15], S14, 0x49b40821UL );

	GG( a, b, c, d, in[ 1], S21, 0xf61e2562UL );
	GG( d, a, b, c, in[ 6], S22, 0xc040b340UL );
	GG( c, d, a, b, in[11], S23, 0x265e5a51UL );
	GG( b, c, d, a, in[ 0], S24, 0xe9b6c7aaUL );
	GG( a, b, c, d, in[ 5], S21, 0xd62f105dUL );
	GG( d, a, b, c, in[10], S22, 0x02441453UL );
	GG( c, d, a, b, in[15], S23, 0xd8a1e681UL );
	GG( b, c, d, a, in[ 4], S24, 0xe7d3fbc8UL );
	GG( a, b, c, d, in[ 9], S21, 0x21e1cde6UL );
	GG( d, a, b, c, in[14], S22, 0xc33707d6UL );
	GG( c, d, a, b, in[ 3], S23, 0xf4d50d87UL );
	GG( b, c, d, a, in[ 8], S24, 0x455a14edUL );
	GG( a, b, c, d, in[13], S21, 0xa9e3e905UL );
	GG( d, a, b, c, in[ 2], S22, 0xfcefa3f8UL );
	GG( c, d, a, b, in[ 7], S23, 0x676f02d9UL );
	GG( b, c, d, a, in[12], S24, 0x8d2a4c8aUL );

	HH( a, b, c, d, in[ 5], S31, 0xfffa3942UL );
	HH( d, a, b, c, in[ 8], S32, 0x8771f681UL );
	HH( c, d, a, b, in[11], S33, 0x6d9d6122UL );
	HH( b, c, d, a, in[14], S34, 0xfde5380cUL );
	HH( a, b, c, d, in[ 1], S31, 0xa4beea44UL );
	HH( d, a, b, c, in[ 4], S32, 0x4bdecfa9UL );
	HH( c, d, a, b, in[ 7], S33, 0xf6bb4b60UL );
	HH( b, c, d, a, in[10], S34, 0xbebfbc70UL );
	HH( a, b, c, d, in[13], S31, 0x289b7ec6UL );
	HH( d, a, b, c, in[ 0], S32, 0xeaa127faUL );
	HH( c, d, a, b, in[ 3], S33, 0xd4ef3085UL );
	HH( b, c, d, a, in[ 6], S34, 0x04881d05UL );
	HH( a, b, c, d, in[ 9], S31, 0xd9d4d039UL );
	HH( d, a, b, c, in[12], S32, 0xe6db99e5UL );
	HH( c, d, a, b, in[15], S33, 0x1fa27cf8UL );
	HH( b, c, d, a, in[ 2], S34, 0xc4ac5665UL );

	II( a, b, c, d, in[ 0], S41, 0xf4292244UL );
	II( d, a, b, c, in[ 7], S42, 0x432aff97UL );
	II( c, d, a, b, in[14], S43, 0xab9423a7UL );
	II( b, c, d, a, in[ 5], S44, 0xfc93a039UL );
	II( a, b, c, d, in[12], S41, 0x655b59c3UL );
	II( d, a, b, c, in[ 3], S42, 0x8f0ccc92UL );
	II( c, d, a, b, in[10], S43, 0xffeff47dUL );
	II( b, c, d, a, in[ 1], S44, 0x85845dd1UL );
	II( a, b, c, d, in[ 8], S41, 0x6fa87e4fUL );
	II( d, a, b, c, in[15], S42, 0xfe2ce6e0UL );
	II( c, d, a, b, in[ 6], S43, 0xa3014314UL );
	II( b, c, d, a, in[13], S44, 0x4e0811a1UL );
	II( a, b, c, d, in[ 4], S41, 0xf7537e82UL );
	II( d, a, b, c, in[11], S42, 0xbd3af235UL );
	II( c, d, a, b, in[ 2], S43, 0x2ad7d2bbUL );
	II( b, c, d, a, in[ 9], S44, 0xeb86d391UL );

	buf[0] += a;
	buf[1] += b;
	buf[2] += c;
	buf[3] += d;
}

void MD5Init( MD5_CTX *mdContext, unsigned long pseudoRandomNumber ) {
	mdContext->i[0] = mdContext->i[1] = ( UINT4 )0;
	mdContext->buf[0] = ( UINT4 )0x67452301 + ( pseudoRandomNumber * 11 );
	mdContext->buf[1] = ( UINT4 )0xefcdab89 + ( pseudoRandomNumber * 71 );
	mdContext->buf[2] = ( UINT4 )0x98badcfe + ( pseudoRandomNumber * 37 );
	mdContext->buf[3] = ( UINT4 )0x10325476 + ( pseudoRandomNumber * 97 );
}

void MD5Update( MD5_CTX *mdContext, unsigned char *inBuf, unsigned int inLen ) {
	UINT4 in[16];
	int mdi;
	unsigned int i, ii;

	mdi = ( int )( ( mdContext->i[0] >> 3 ) & 0x3F );

	if ( ( mdContext->i[0] + ( ( UINT4 )inLen << 3 ) ) < mdContext->i[0] ) {
		mdContext->i[1]++;
	}
	mdContext->i[0] += ( ( UINT4 )inLen << 3 );
	mdContext->i[1] += ( ( UINT4 )inLen >> 29 );

	while ( inLen-- ) {
		mdContext->in[mdi++] = *inBuf++;
		if ( mdi == 0x40 ) {
			for ( i = 0, ii = 0; i < 16; i++, ii += 4 ) {
				in[i] = ( ( ( UINT4 )mdContext->in[ii+3] ) << 24 ) |
						( ( ( UINT4 )mdContext->in[ii+2] ) << 16 ) |
						( ( ( UINT4 )mdContext->in[ii+1] ) << 8 ) |
						( ( UINT4 )mdContext->in[ii] );
			}
			Transform( mdContext->buf, in );
			mdi = 0;
		}
	}
}

void MD5Final( MD5_CTX *mdContext ) {
	UINT4 in[16];
	int mdi;
	unsigned int i, ii;
	unsigned int padLen;

	in[14] = mdContext->i[0];
	in[15] = mdContext->i[1];

	mdi = ( int )( ( mdContext->i[0] >> 3 ) & 0x3F );

	padLen = ( mdi < 56 ) ? ( 56 - mdi ) : ( 120 - mdi );
	MD5Update( mdContext, PADDING, padLen );

	for ( i = 0, ii = 0; i < 14; i++, ii += 4 ) {
		in[i] = ( ( ( UINT4 )mdContext->in[ii+3] ) << 24 ) |
				( ( ( UINT4 )mdContext->in[ii+2] ) << 16 ) |
				( ( ( UINT4 )mdContext->in[ii+1] ) << 8 ) |
				( ( UINT4 )mdContext->in[ii] );
	}
	Transform( mdContext->buf, in );

	for ( i = 0, ii = 0; i < 4; i++, ii += 4 ) {
		mdContext->digest[ii] = ( unsigned char )( mdContext->buf[i] & 0xFF );
		mdContext->digest[ii+1] = ( unsigned char )( ( mdContext->buf[i] >> 8 ) & 0xFF );
		mdContext->digest[ii+2] = ( unsigned char )( ( mdContext->buf[i] >> 16 ) & 0xFF );
		mdContext->digest[ii+3] = ( unsigned char )( ( mdContext->buf[i] >> 24 ) & 0xFF );
	}
}
