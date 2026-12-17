/*
 * The __OINK loader's DES: Phil Karn's public-domain software DES (KA9Q,
 * 1986, after Jim Gillogly's 1977 program), adapted by the protection's
 * authors: the key schedule is passed in instead of kept in a global, the
 * initial and final permutations are done once around all the rounds, and
 * there is triple DES (EDE) in CBC mode on top. Decompiled from the
 * engine's __OINK segment; the function names are Karn's where his
 * functions survive, ours otherwise.
 */
#define NULL 0

void *malloc( unsigned long size );
void free( void *p );

/* initial permutation IP */
static char ip[] = {
	58, 50, 42, 34, 26, 18, 10, 2, 60, 52, 44, 36, 28, 20, 12, 4,
	62, 54, 46, 38, 30, 22, 14, 6, 64, 56, 48, 40, 32, 24, 16, 8,
	57, 49, 41, 33, 25, 17, 9, 1, 59, 51, 43, 35, 27, 19, 11, 3,
	61, 53, 45, 37, 29, 21, 13, 5, 63, 55, 47, 39, 31, 23, 15, 7
};

/* final permutation IP^-1 */
static char fp[] = {
	40, 8, 48, 16, 56, 24, 64, 32, 39, 7, 47, 15, 55, 23, 63, 31,
	38, 6, 46, 14, 54, 22, 62, 30, 37, 5, 45, 13, 53, 21, 61, 29,
	36, 4, 44, 12, 52, 20, 60, 28, 35, 3, 43, 11, 51, 19, 59, 27,
	34, 2, 42, 10, 50, 18, 58, 26, 33, 1, 41, 9, 49, 17, 57, 25
};

/* permuted choice table (key) */
static unsigned char pc1[] = {
	57, 49, 41, 33, 25, 17, 9, 1, 58, 50, 42, 34, 26, 18,
	10, 2, 59, 51, 43, 35, 27, 19, 11, 3, 60, 52, 44, 36,
	63, 55, 47, 39, 31, 23, 15, 7, 62, 54, 46, 38, 30, 22,
	14, 6, 61, 53, 45, 37, 29, 21, 13, 5, 28, 20, 12, 4
};

/* number left rotations of pc1 */
static char totrot[] = {
	1, 2, 4, 6, 8, 10, 12, 14, 15, 17, 19, 21, 23, 25, 27, 28
};

/* permuted choice key (table) */
static char pc2[] = {
	14, 17, 11, 24, 1, 5, 3, 28, 15, 6, 21, 10,
	23, 19, 12, 4, 26, 8, 16, 7, 27, 20, 13, 2,
	41, 52, 31, 37, 47, 55, 30, 40, 51, 45, 33, 48,
	44, 49, 39, 56, 34, 53, 46, 42, 50, 36, 29, 32
};

/* The (in)famous S-boxes */
static char si[8][64] = {
	/* S1 */
	{ 14, 4, 13, 1, 2, 15, 11, 8, 3, 10, 6, 12, 5, 9, 0, 7,
	  0, 15, 7, 4, 14, 2, 13, 1, 10, 6, 12, 11, 9, 5, 3, 8,
	  4, 1, 14, 8, 13, 6, 2, 11, 15, 12, 9, 7, 3, 10, 5, 0,
	  15, 12, 8, 2, 4, 9, 1, 7, 5, 11, 3, 14, 10, 0, 6, 13 },
	/* S2 */
	{ 15, 1, 8, 14, 6, 11, 3, 4, 9, 7, 2, 13, 12, 0, 5, 10,
	  3, 13, 4, 7, 15, 2, 8, 14, 12, 0, 1, 10, 6, 9, 11, 5,
	  0, 14, 7, 11, 10, 4, 13, 1, 5, 8, 12, 6, 9, 3, 2, 15,
	  13, 8, 10, 1, 3, 15, 4, 2, 11, 6, 7, 12, 0, 5, 14, 9 },
	/* S3 */
	{ 10, 0, 9, 14, 6, 3, 15, 5, 1, 13, 12, 7, 11, 4, 2, 8,
	  13, 7, 0, 9, 3, 4, 6, 10, 2, 8, 5, 14, 12, 11, 15, 1,
	  13, 6, 4, 9, 8, 15, 3, 0, 11, 1, 2, 12, 5, 10, 14, 7,
	  1, 10, 13, 0, 6, 9, 8, 7, 4, 15, 14, 3, 11, 5, 2, 12 },
	/* S4 */
	{ 7, 13, 14, 3, 0, 6, 9, 10, 1, 2, 8, 5, 11, 12, 4, 15,
	  13, 8, 11, 5, 6, 15, 0, 3, 4, 7, 2, 12, 1, 10, 14, 9,
	  10, 6, 9, 0, 12, 11, 7, 13, 15, 1, 3, 14, 5, 2, 8, 4,
	  3, 15, 0, 6, 10, 1, 13, 8, 9, 4, 5, 11, 12, 7, 2, 14 },
	/* S5 */
	{ 2, 12, 4, 1, 7, 10, 11, 6, 8, 5, 3, 15, 13, 0, 14, 9,
	  14, 11, 2, 12, 4, 7, 13, 1, 5, 0, 15, 10, 3, 9, 8, 6,
	  4, 2, 1, 11, 10, 13, 7, 8, 15, 9, 12, 5, 6, 3, 0, 14,
	  11, 8, 12, 7, 1, 14, 2, 13, 6, 15, 0, 9, 10, 4, 5, 3 },
	/* S6 */
	{ 12, 1, 10, 15, 9, 2, 6, 8, 0, 13, 3, 4, 14, 7, 5, 11,
	  10, 15, 4, 2, 7, 12, 9, 5, 6, 1, 13, 14, 0, 11, 3, 8,
	  9, 14, 15, 5, 2, 8, 12, 3, 7, 0, 4, 10, 1, 13, 11, 6,
	  4, 3, 2, 12, 9, 5, 15, 10, 11, 14, 1, 7, 6, 0, 8, 13 },
	/* S7 */
	{ 4, 11, 2, 14, 15, 0, 8, 13, 3, 12, 9, 7, 5, 10, 6, 1,
	  13, 0, 11, 7, 4, 9, 1, 10, 14, 3, 5, 12, 2, 15, 8, 6,
	  1, 4, 11, 13, 12, 3, 7, 14, 10, 15, 6, 8, 0, 5, 9, 2,
	  6, 11, 13, 8, 1, 4, 10, 7, 9, 5, 0, 15, 14, 2, 3, 12 },
	/* S8 */
	{ 13, 2, 8, 4, 6, 15, 11, 1, 10, 9, 3, 14, 5, 0, 12, 7,
	  1, 15, 13, 8, 10, 3, 7, 4, 12, 5, 6, 11, 0, 14, 9, 2,
	  7, 11, 4, 1, 9, 12, 14, 2, 0, 6, 10, 13, 15, 3, 5, 8,
	  2, 1, 14, 7, 4, 10, 8, 13, 15, 12, 9, 0, 3, 5, 6, 11 }
};

/* 32-bit permutation function P used on the output of the S-boxes */
static char p32[] = {
	16, 7, 20, 21, 29, 12, 28, 17, 1, 15, 23, 26, 5, 18, 31, 10,
	2, 8, 24, 14, 32, 27, 3, 9, 19, 13, 30, 6, 22, 11, 4, 25
};

/* bit 0 is left-most in byte */
static int bytebit[] = {
	0200, 0100, 040, 020, 010, 04, 02, 01
};

static int nibblebit[] = {
	010, 04, 02, 01
};

/* Lookup tables initialized once only at startup by desinit() */
static long ( *sp )[64];		/* Combined S and P boxes */
static char ( *iperm )[16][8];	/* Initial and final permutations */
static char ( *fperm )[16][8];

/* Initialize the lookup table for the combined S and P boxes */
static void spinit( void )
{
	char pbox[32];
	int p, i, s, j, rowcol;
	long val;

	/* Compute pbox, the inverse of p32 */
	for ( p = 0; p < 32; p++ ) {
		for ( i = 0; i < 32; i++ ) {
			if ( p32[i] - 1 == p ) {
				pbox[p] = i;
				break;
			}
		}
	}
	for ( s = 0; s < 8; s++ ) {			/* For each S-box */
		for ( i = 0; i < 64; i++ ) {		/* For each possible input */
			val = 0;
			/* The row number is formed from the first and last
			 * bits; the column number is from the middle 4
			 */
			rowcol = ( i & 32 ) | ( ( i & 1 ) ? 16 : 0 ) | ( ( i >> 1 ) & 0xf );
			for ( j = 0; j < 4; j++ ) {	/* For each output bit */
				if ( si[s][rowcol] & ( 8 >> j ) ) {
					val |= 1L << ( 31 - pbox[4 * s + j] );
				}
			}
			sp[s][i] = val;
		}
	}
}

/* Byte swap a long */
static unsigned long byteswap( unsigned long x )
{
	char *cp, tmp;

	cp = (char *)&x;
	tmp = cp[3];
	cp[3] = cp[0];
	cp[0] = tmp;

	tmp = cp[2];
	cp[2] = cp[1];
	cp[1] = tmp;

	return x;
}

/* initialize a perm array */
static void perminit( char perm[16][16][8], char p[64] )
{
	int l, j, k;
	int i, m;

	/* Clear the permutation array */
	for ( i = 0; i < 16; i++ )
		for ( j = 0; j < 16; j++ )
			for ( k = 0; k < 8; k++ )
				perm[i][j][k] = 0;

	for ( i = 0; i < 16; i++ )		/* each input nibble position */
		for ( j = 0; j < 16; j++ )	/* each possible input nibble */
			for ( k = 0; k < 64; k++ ) {	/* each output bit position */
				l = (unsigned char)p[k] - 1;	/* where does this bit come from*/
				if ( ( l >> 2 ) != i )		/* does it come from input posn?*/
					continue;		/* if not, bit k is 0	 */
				if ( !( j & nibblebit[l & 3] ) )
					continue;		/* any such bit in input? */
				m = k & 07;			/* which bit is this in the byte*/
				perm[i][j][k >> 3] |= bytebit[m];
			}
}

/* Allocate space and initialize the DES lookup arrays */
int desinit( void )
{
	if ( sp != NULL ) {
		/* Already initialized */
		return 0;
	}
	if ( ( sp = (long ( * )[64])malloc( sizeof( long ) * 8 * 64 ) ) == NULL ) {
		return -1;
	}
	spinit();
	iperm = (char ( * )[16][8])malloc( sizeof( char ) * 16 * 16 * 8 );
	if ( iperm == NULL ) {
		free( (char *)sp );
		return -1;
	}
	perminit( iperm, ip );
	fperm = (char ( * )[16][8])malloc( sizeof( char ) * 16 * 16 * 8 );
	if ( fperm == NULL ) {
		free( (char *)sp );
		free( (char *)iperm );
		return -1;
	}
	perminit( fperm, fp );
	return 0;
}

/* Free up storage used by DES */
void desdone( void )
{
	if ( sp == NULL )
		return;	/* Already done */

	free( (char *)sp );
	if ( iperm != NULL )
		free( (char *)iperm );
	if ( fperm != NULL )
		free( (char *)fperm );

	sp = NULL;
	iperm = NULL;
	fperm = NULL;
}

/* desinit() with the caller's allocator (the loader passes NewPtr) */
int desinit2( void *( *alloc )( unsigned long ), void ( *dealloc )( void * ) )
{
	if ( sp != NULL ) {
		return 0;
	}
	if ( ( sp = (long ( * )[64])alloc( sizeof( long ) * 8 * 64 ) ) == NULL ) {
		return -1;
	}
	spinit();
	iperm = (char ( * )[16][8])alloc( sizeof( char ) * 16 * 16 * 8 );
	if ( iperm == NULL ) {
		dealloc( (char *)sp );
		return -1;
	}
	perminit( iperm, ip );
	fperm = (char ( * )[16][8])alloc( sizeof( char ) * 16 * 16 * 8 );
	if ( fperm == NULL ) {
		dealloc( (char *)sp );
		dealloc( (char *)iperm );
		return -1;
	}
	perminit( fperm, fp );
	return 0;
}

/* desdone() with the caller's deallocator (DisposePtr) */
void desdone2( void ( *dealloc )( void * ) )
{
	if ( sp == NULL )
		return;

	dealloc( (char *)sp );
	if ( iperm != NULL )
		dealloc( (char *)iperm );
	if ( fperm != NULL )
		dealloc( (char *)fperm );

	sp = NULL;
	iperm = NULL;
	fperm = NULL;
}

/* Set key (initialize key schedule array) */
void setkey( char *key, char kn[16][8] )
{
	char pc1m[56];		/* place to modify pc1 into */
	char pcr[56];		/* place to rotate pc1 into */
	int i, j, l;
	int m;
	unsigned char *k = (unsigned char *)key;

	/* Clear key schedule */
	for ( i = 0; i < 16; i++ )
		for ( j = 0; j < 8; j++ )
			kn[i][j] = 0;

	for ( j = 0; j < 56; j++ ) {		/* convert pc1 to bits of key */
		l = pc1[j] - 1;			/* integer bit location	 */
		m = l & 07;			/* find bit		 */
		pc1m[j] = ( k[l >> 3] &		/* find which key byte l is in */
			bytebit[m] )		/* and which bit of that byte */
			? 1 : 0;		/* and store 1-bit result */
	}
	for ( i = 0; i < 16; i++ ) {		/* key chunk for each iteration */
		for ( j = 0; j < 56; j++ )	/* rotate pc1 the right amount */
			pcr[j] = pc1m[( l = j + totrot[i] ) < ( j < 28 ? 28 : 56 ) ? l : l - 28];
			/* rotate left and right halves independently */
		for ( j = 0; j < 48; j++ ) {	/* select bits individually */
			/* check bit that goes to kn[j] */
			if ( pcr[pc2[j] - 1] ) {
				/* mask it in if it's there */
				l = j % 6;
				kn[i][j / 6] |= bytebit[l] >> 2;
			}
		}
	}
}

/* copy one 8-byte block */
static void copyblock( void *to, void *from )
{
	unsigned char *s = (unsigned char *)from;
	unsigned char *d = (unsigned char *)to;
	int i;

	for ( i = 0; i < 8; i++ )
		d[i] = s[i];
}

/* Permute inblock with perm */
static void permute( char *inblock, char perm[16][16][8], char *outblock )
{
	int i, j;
	unsigned char *ib, *ob;	/* ptr to input or output block */
	char *p, *q;

	if ( perm == NULL ) {
		/* No permutation, just copy */
		copyblock( outblock, inblock );
		return;
	}
	/* Clear output block	 */
	for ( i = 8, ob = (unsigned char *)outblock; i != 0; i-- )
		*ob++ = 0;

	ib = (unsigned char *)inblock;
	for ( j = 0; j < 16; j += 2, ib++ ) {	/* for each input nibble */
		ob = (unsigned char *)outblock;
		p = perm[j][( *ib >> 4 ) & 017];
		q = perm[j + 1][*ib & 017];
		for ( i = 8; i != 0; i-- ) {	/* and each output byte */
			*ob++ |= *p++ | *q++;	/* OR the masks together*/
		}
	}
}

/* The nonlinear function f(r,k), the heart of DES */
static long f( unsigned long r, unsigned char subkey[8] )
{
	unsigned long rval, rt;

	/* Run E(R) ^ K through the combined S & P boxes
	 * This code takes advantage of a convenient regularity in
	 * E, namely that each group of 6 bits in E(R) feeding
	 * a single S-box is a contiguous segment of R.
	 */
	rt = ( r >> 1 ) | ( ( r & 1 ) ? 0x80000000 : 0 );
	rval = 0;
	rval |= sp[0][( ( rt >> 26 ) ^ *subkey++ ) & 0x3f];
	rval |= sp[1][( ( rt >> 22 ) ^ *subkey++ ) & 0x3f];
	rval |= sp[2][( ( rt >> 18 ) ^ *subkey++ ) & 0x3f];
	rval |= sp[3][( ( rt >> 14 ) ^ *subkey++ ) & 0x3f];
	rval |= sp[4][( ( rt >> 10 ) ^ *subkey++ ) & 0x3f];
	rval |= sp[5][( ( rt >> 6 ) ^ *subkey++ ) & 0x3f];
	rval |= sp[6][( ( rt >> 2 ) ^ *subkey++ ) & 0x3f];
	rt = ( r << 1 ) | ( r >> 31 );
	rval |= sp[7][( rt ^ *subkey ) & 0x3f];
	return rval;
}

/* Do one DES cipher round */
static void round( int num, unsigned long *block, char kn[16][8] )
{
	/* The rounds are numbered from 0 to 15. On even rounds
	 * the right half is fed to f() and the result exclusive-ORs
	 * the left half; on odd rounds the reverse is done.
	 */
	if ( num & 1 ) {
		block[1] ^= f( block[0], (unsigned char *)kn[num] );
	} else {
		block[0] ^= f( block[1], (unsigned char *)kn[num] );
	}
}

/* the 16 rounds on an already permuted block: 1 encrypts, 2 decrypts */
static void des_rounds( unsigned long *block, char kn[16][8], int mode )
{
	unsigned long work[2];
	int i;
	unsigned long tmp;

	copyblock( work, block );
	work[0] = byteswap( work[0] );
	work[1] = byteswap( work[1] );
	if ( mode == 1 ) {
		/* Do the 16 rounds */
		for ( i = 0; i < 16; i++ )
			round( i, work, kn );
		/* Left/right half swap */
		tmp = work[0];
		work[0] = work[1];
		work[1] = tmp;
	} else {
		/* Left/right half swap */
		tmp = work[0];
		work[0] = work[1];
		work[1] = tmp;
		/* Do the 16 rounds in reverse order */
		for ( i = 15; i >= 0; i-- )
			round( i, work, kn );
	}
	work[0] = byteswap( work[0] );
	work[1] = byteswap( work[1] );
	copyblock( block, work );
}

/* triple DES, encrypt-decrypt-encrypt */
void des3_encrypt( char *block, char kn1[16][8], char kn2[16][8], char kn3[16][8] )
{
	unsigned long work[2];

	permute( block, iperm, (char *)work );
	des_rounds( work, kn1, 1 );
	des_rounds( work, kn2, 2 );
	des_rounds( work, kn3, 1 );
	permute( (char *)work, fperm, block );
}

/* triple DES, decrypt-encrypt-decrypt */
void des3_decrypt( char *block, char kn1[16][8], char kn2[16][8], char kn3[16][8] )
{
	unsigned long work[2];

	permute( block, iperm, (char *)work );
	des_rounds( work, kn1, 2 );
	des_rounds( work, kn2, 1 );
	des_rounds( work, kn3, 2 );
	permute( (char *)work, fperm, block );
}

/* single DES on one block */
void des_block( char *block, char kn[16][8], int mode )
{
	unsigned long work[2];

	permute( block, iperm, (char *)work );
	des_rounds( work, kn, mode );
	permute( (char *)work, fperm, block );
}

/* triple DES in CBC mode over len bytes: 1 encrypts, 2 decrypts */
void des3_cbc( char *in, char *out, int len, char kn1[16][8], char kn2[16][8], char kn3[16][8], char *iv, int mode )
{
	int n = len;
	unsigned long chain[2];
	unsigned long block[2];

	if ( mode == 1 ) {
		copyblock( chain, iv );
		while ( n > 0 ) {
			copyblock( block, in );
			block[0] ^= chain[0];
			block[1] ^= chain[1];
			des3_encrypt( (char *)block, kn1, kn2, kn3 );
			copyblock( chain, block );
			copyblock( out, block );
			in += 8;
			out += 8;
			n -= 8;
		}
	} else {
		copyblock( chain, iv );
		while ( n > 0 ) {
			copyblock( block, in );
			des3_decrypt( (char *)block, kn1, kn2, kn3 );
			block[0] ^= chain[0];
			block[1] ^= chain[1];
			copyblock( chain, in );
			copyblock( out, block );
			in += 8;
			out += 8;
			n -= 8;
		}
	}
}

/* single DES on one block, leaving the input alone */
void des_ecb( char *in, char *out, char kn[16][8], int mode )
{
	((unsigned long *)out)[0] = ((unsigned long *)in)[0];
	((unsigned long *)out)[1] = ((unsigned long *)in)[1];
	des_block( out, kn, mode );
}
