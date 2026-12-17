/*
 * SecuROM for Mac: the timing engine ("Secunda"). Measures how long the
 * drive takes to read across the gaps CalcLspModif placed, calibrates the
 * line speed, and decides from the timings whether the disc is original.
 * Decompiled from the __OINK bundle; names from its symbol table. Many of
 * the globals are left over from the Windows code (ASPI, SPTI, NT).
 */
#include "securom.h"

extern unsigned char *readbuf;
extern int ***CalibTimings;
extern int **CountCalibTimings;

float secunda_decision( int *timings, int count, int gap, int zero, float jitter );

char *executables_name = 0;
int OperatingSystem = 0;
char bASPI = 0;
char bWindowsNT = 0;
short last_val[13] = { 0x42 };
int calib_extra_random_read = 0;
int calib_extra_random_read_failed = 0;
int test_extra_random_read = 0;
int test_extra_random_read_failed = 0;
int calib_seek_read_failed = 0;
int calib_seek_read = 0;
int test_seek_read_failed = 0;
int test_seek_read = 0;
int RescanBus = 0;
int AspiAdapters = -1;
char HaveAspi = 0;
char HaveSpti = 0;
int OFFSET_SECTORS = 150;
float THRESHOLD_FOR_ORIG = 0.0f;
int nBinDataIndex = 0;
int calib_shortcut = 1;
int calib_readsector_shortcut = 0;
int test_readsector_shortcut = 0;
int dummy_reads_shortcut = 0;
int boost_priority = 0;
int count_read_sector_failed = 0;
float EXCESSIVE_READTIME = 350.0f;
int count_excessive_readtime = 0;
int count_measurement_points = 0;
int measurement_points = 0;
int keybase_code_length = -1;
unsigned char *keybase_code = 0;
int SectionCount = 4;
int opt_skip = 0;
int opt_section = 0;
int GapCount[11] = { -1, -1, -1, -1 };
int CD_Gaps[4][16] = {
	{ 29, 39, 13, 9, 64, 83, 121, 125 },
	{ 29, 39, 13, 9, 64, 83, 121, 125 },
	{ 29, 39, 13, 9, 64, 83, 121, 125 },
	{ 29, 39, 13, 9, 64, 83, 121, 125 }
};
int CD_LongSkipGaps[16] = { 83, 121, 125 };
int DVD_Gaps[4][16] = {
	{ 16, 32, 64, 160, 128 },
	{ 16, 32, 64, 160, 128 },
	{ 16, 32, 64, 160, 128 },
	{ 16, 32, 64, 160, 128 }
};
int DVD_LongSkipGaps[16] = { 16, 32, 64, 160, 128 };
int init = 0x30;

/* the gap tables, one row of up to 16 gaps per section */
typedef int GAPS[4][16];

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

float SwitchValue_CD_DVD_float( float cd, float dvd )
{
	if ( CheckIfDVD() ) {
		return dvd;
	}
	return cd;
}

int *SwitchValue_CD_DVD_IntPointer( int *cd, int *dvd )
{
	return CheckIfDVD() ? dvd : cd;
}

Boolean read_sector( int sector, int size, void *buf )
{
	Boolean ok;

	ok = doRead( readbuf, sector, 1 ) != 0;
	memcpy( buf, readbuf, size );
	return ok;
}

int compute_gap_count( int section )
{
	int n;

	for ( n = 0; ( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[section][n] > 0; n++ ) {
	}
	return n;
}

int compute_fitting_gaps( int section, int start, int factor )
{
	int limit;
	int total;
	int n;

	total = 0;
	n = start - 1;
	if ( CheckIfDVD() ) {
		limit = 0x210;
	} else {
		limit = 0x84;
	}
	while ( total < limit && GapCount[section] > n ) {
		n++;
		total += ( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[section][n] * factor;
	}
	return n - 1;
}

int compute_sectors_used( int section, int from, int to )
{
	int total;
	int n;

	total = 0;
	for ( n = from; n <= to; n++ ) {
		total += ( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[section][n];
	}
	return total;
}

/* the gap whose calibration timings separate best */
float determine_opt_skip( int *skip, int *section )
{
	int s;
	float best;
	int g;
	float score;
	float jitter;

	best = -1.0f;
	*skip = -1;
	*section = -1;
	for ( s = 0; s < SectionCount; s++ ) {
		for ( g = 0; g < GapCount[s]; g++ ) {
			if ( CountCalibTimings[s][g] > 0 ) {
				jitter = CheckIfDVD() ? 0.02f : 0.03f;
				score = secunda_decision( CalibTimings[s][g], CountCalibTimings[s][g],
					( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[s][g], 0, jitter );
				if ( score > best ) {
					best = score;
					*skip = ( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[s][g];
					*section = s;
				}
			}
		}
	}
	return best;
}
