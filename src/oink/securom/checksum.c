/*
 * SecuROM for Mac: checksums. GetDwordCheckSum sums a buffer as 32-bit
 * words; CheckSector16SecurityAddOn checks the SecuROM record in sector 16.
 * Decompiled from the __OINK bundle; names from its symbol table.
 */
#include "securom.h"

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

int GetDwordCheckSum( void *data, int size )
{
	unsigned int *p;
	unsigned int sum;
	unsigned int i;

	p = data;
	sum = 0;
	for ( i = 0; i < (unsigned int)size / 4; i++ ) {
		/* the word goes through a pointer-typed local in the original */
		unsigned char *v = (unsigned char *)p[i];

		sum += (unsigned int)v;
	}
	return sum;
}

/* MD5 of the data, folded to 32 bits */
int GenerateHash( void *data, int len )
{
	MD5_CTX ctx;
	unsigned int hash;

	MD5Init( &ctx );
	MD5Update( &ctx, data, len );
	MD5Final( &ctx );
	hash = ( (unsigned int *)ctx.digest )[0] ^ ( (unsigned int *)ctx.digest )[1] ^ ( (unsigned int *)ctx.digest )[2] ^
		( (unsigned int *)ctx.digest )[3];
	return CFSwapInt32LittleToHost( hash );
}

/* the SecuROM record in sector 16 (2048 bytes) */
struct sector16 {
	unsigned char head[0x54];
	unsigned char data[0x768];
	unsigned int keys[12];
	unsigned int hash;
	unsigned char tail[0x10];
};

/* bit 0-2: the three key checksums, bit 3: the hash of the key block */
int CheckSector16SecurityAddOn( unsigned char *sector )
{
	struct sector16 *p;
	int result;
	unsigned char *data;
	unsigned int checksum;
	unsigned int key;
	unsigned int sum1;
	unsigned int sum2;
	unsigned int sum3;
	unsigned int hash;
	unsigned int h;

	p = (struct sector16 *)sector;
	result = 0;
	data = (unsigned char *)p + 0x54;
	key = CFSwapInt32LittleToHost( p->keys[10] );
	sum1 = CFSwapInt32LittleToHost( p->keys[0] );
	sum2 = CFSwapInt32LittleToHost( p->keys[3] );
	sum3 = CFSwapInt32LittleToHost( p->keys[7] );
	hash = CFSwapInt32LittleToHost( p->hash );
	checksum = GetDwordCheckSum( data, 0x7ac );
	if ( ( sum1 ^ checksum ^ key ) == 0x1234abcd ) {
		result |= 1;
	}
	if ( ( sum2 ^ checksum ^ key ) == 0x5689cdfa ) {
		result |= 2;
	}
	if ( ( sum3 ^ checksum ^ key ) == 0x6532ace0 ) {
		result |= 4;
	}
	h = GenerateHash( p->keys, 0x30 );
	if ( h == hash ) {
		result |= 8;
	}
	return result;
}
