/*
 * SecuROM for Mac: the expected disc layout. CalcLspModif works out, from the
 * project's keys, where the 4 x 9 measurement ranges and their 8 gaps lie on
 * the disc, scaled for CD or DVD read speed.
 * Decompiled from the __OINK bundle; names from its symbol table where it has
 * them (the locals and the parameter struct are ours).
 */
#include "securom.h"

/* a block number in read-time units, as the timing checks compare it */
#define CONV( x ) ( (unsigned int)( ( x ) * factor ) + offset )

/* the next measurement point: 360 blocks on, with a key-derived jitter */
#define STEP() \
	v14 += 100; \
	v14 = v14 - rnd[k] + 128; \
	k++; \
	v14 += 132; \
	v10 += 232; \
	v14 += rnd[k]; \
	v10 += 128;

#define EMIT() \
	if ( nominal ) { \
		buf[( *nBuf )++] = CONV( v10 ); \
	} else { \
		buf[( *nBuf )++] = CONV( v14 ); \
	}

#define STORE( dst ) \
	if ( nominal ) { \
		dst = CONV( v10 ); \
	} else { \
		dst = CONV( v14 ); \
	}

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

void CalcLspModif( unsigned int base, unsigned char *key, unsigned char *checker, Boolean nominal,
	unsigned short *count, LSPMOD lsp[][9], unsigned short *nBuf, int *buf, struct lspParams *params,
	int offset, Boolean isDVD )
{
	int i;
	int j;
	int n;
	int k;
	Boolean flag;
	unsigned char mask;
	unsigned int v14;
	unsigned int v10;
	float factor;
	unsigned char rnd[1024];

	params->gapStep = 100;
	params->gapStep2 = 132;
	params->gapStep3 = 128;
	if ( isDVD ) {
		params->jitter = 0.02f;
	} else {
		params->jitter = 0.03f;
	}
	if ( isDVD ) {
		factor = 4.0f;
	} else {
		factor = 1.0f;
	}
	params->factor = factor;
	*count = 0;
	*nBuf = 0;
	flag = 1;
	k = 0;
	for ( i = 0; i < 1024; i++ ) {
		if ( nominal ) {
			rnd[i] = 0x80;
		} else {
			rnd[i] = ( checker[i % 9] ^ ( key[i % 8] + i ) ) / 4 * 4 % 128;
		}
	}
	for ( i = 0; i < 4; i++ ) {
		v14 = i * 67500;
		v10 = i * 67500;
		v14 += ( base - 3600 ) / 4 * 4;
		v10 += ( base - 3600 ) / 4 * 4;
		v14 = v14 + rnd[k] - 128;
		for ( j = 0; j < 9; j++ ) {
			if ( !flag ) {
				EMIT();
				flag = 1;
			}
			STEP();
			STORE( lsp[i][j].start );
			( *count )++;
			EMIT();
			flag = 0;
			STEP();
			STORE( lsp[i][j].end );
			( *count )++;
			mask = 0x80;
			for ( n = 0; n < 8; n++ ) {
				if ( key[j] & mask ) {
					if ( flag == 1 ) {
						EMIT();
						flag = 0;
					}
					STEP();
					STORE( lsp[i][j].gap[n] );
					( *count )++;
				} else {
					if ( flag == 0 ) {
						EMIT();
						flag = 1;
					}
					STEP();
					STORE( lsp[i][j].gap[n] );
					( *count )++;
				}
				mask >>= 1;
			}
		}
		if ( flag == 1 ) {
			EMIT();
			flag = 0;
		}
		STEP();
		EMIT();
		flag = 1;
		STEP();
	}
}
