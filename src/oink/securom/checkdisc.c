/*
 * SecuROM for Mac: the disc check.
 * Decompiled from the __OINK bundle; names from its symbol table.
 */
#include "securom.h"

LSPMOD LspModif[4 * 9];
LSPMOD origLspModif[4 * 9];
extern KEY key_base;
extern KEY checker_key;

/* checkdisc's view of RecordSecundaData (see secunda.c) */
int RecordSecundaData( unsigned char *buf );

/*
 * checkdisc's view of CalcLspModif (see lspmodif.c): the original passes its
 * byte buffers and keys without conversions, so it was declared with these
 * types where it was called.
 */
void CalcLspModif( int base, KEY *keyBase, KEY *checkerKey, Boolean b, unsigned char *out1,
	LSPMOD *lsp, unsigned char *out2, unsigned char *buf1, unsigned char *buf2, int zero, Boolean isDVD );

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

int checkdisc( int *binData )
{
	char flag;
	int skip;
	Boolean isDVD;
	Boolean b = 0;
	int count;
	int done = 0;
	unsigned int startBlock;
	int addOn;
	int checksum;
	int n;
	int k;
	float result = -99.0f;
	unsigned char sector[2352];
	unsigned char out1[3];
	unsigned char out2[2];
	unsigned char lspBuf[1474];
	char cd001[] = "\001CD001";
	unsigned char buf2[14];
	unsigned char recBuf[7];
	unsigned char readBuf[4096];
	unsigned char *sector16;
	int record;
	int secunda;
	Boolean strict = 1;
	int j;
	int i;

	isDVD = CheckIfDVD();
	ignore( "te" );
	CalcLspModif( base, &key_base, &checker_key, b, out1, origLspModif, out2, lspBuf, buf2, 0, isDVD );
	ignore( "te" );
	count = 100000;
	skip = 0;
	startBlock = getStartBlock();
	ignore( "te" );
	for ( n = 0; n < 9; n++ ) {
		LspModif[n].start = origLspModif[n].start + startBlock;
		LspModif[n].end = origLspModif[n].end + startBlock;
		for ( k = 0; k < 8; k++ ) {
			LspModif[n].gap[k] = origLspModif[n].gap[k] + startBlock;
		}
	}
	if ( skip != 1 ) {
		getSector16( sector );
		for ( j = 0; j < 2352; j++ ) {
			printf( "%02x ", (char)sector[j] );
		}
		addOn = CheckSector16SecurityAddOn( sector );
		ignore( "te" );
		checksum = GetDwordCheckSum( sector + 0x54, 0x7ac );
		ignore( "te" );
		sector16 = sector;
		printf( "checksum: 0x%x, projectID: 0x%x", checksum, projectID );
		if ( checksum == projectID ) {
			ignore( "te" );
		} else if ( checksum == 0 ) {
			ignore( "te" );
		} else {
			ignore( "te" );
		}
		if ( checksum == projectID || checksum == 0 ) {
			ignore( "te" );
			ignore( "te" );
			ignore( "te" );
			ignore( "te" );
			ignore( "te" );
			ignore( "te" );
			ignore( "te" );
			ignore( "te" );
			ignore( "te" );
			for ( i = 0; i < 50; i++ ) {
				doRead( readBuf, i * 2 + 30, 1 );
			}
			if ( *binData == 0 ) {
				done = 1;
				*binData = 1;
				ignore( "te" );
				ignore( "te" );
				secunda = CheckSecunda( strict, count, binData, &flag );
				ignore( "te" );
				result = DecodeSecunda( binData, &flag );
				ignore( "te" );
				ignore( "te" );
			}
			flag = 0;
			if ( result <= -0.1f ) {
				secunda = CheckSecunda( strict, count, binData, &flag );
				ignore( "te" );
				ignore( "te" );
				ignore( "te" );
				record = RecordSecundaData( recBuf );
				ignore( "te" );
				ignore( "te" );
				ignore( "te" );
				ignore( "te" );
				ignore( "te" );
				for ( i = 0; i < 90; i++ ) {
					ignore( "te" );
				}
				ignore( "te" );
				result = DecodeSecunda( binData, &flag );
				ignore( "te" );
				ignore( "te" );
			}
			if ( result <= -0.1f && !done ) {
				flag = 1;
				done = 1;
				ignore( "te" );
				secunda = CheckSecunda( strict, count, binData, &flag );
				result = DecodeSecunda( binData, &flag );
				ignore( "te" );
				ignore( "te" );
			}
			if ( result > -0.1f ) {
				storePreferences();
				printBinData( binData );
				closeDevice();
				return 0;
			}
		}
	}
	return 1;
}

/* operating system ids; the bundle keeps them in this file's 4-byte
   literals, right after its own constants */
const int OSX = 10;
const int OS9 = 9;
