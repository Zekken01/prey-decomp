/*
 * SecuROM for Mac: the timing engine ("Secunda"). Measures how long the
 * drive takes to read across the gaps CalcLspModif placed, calibrates the
 * line speed, and decides from the timings whether the disc is original.
 * Decompiled from the __OINK bundle; names from its symbol table. Many of
 * the globals are left over from the Windows code (ASPI, SPTI, NT).
 */
#include "securom.h"

extern unsigned char *readbuf;
/* one timed read: how long it took and where */
struct timing {
	float time;
	int unknown[3];
	int sector;
};

extern struct timing ***CalibTimings;
extern int **CountCalibTimings;
extern UInt64 ClockFreq;
extern struct timing *TestTimings;
extern int CountTestTimings;

float secunda_decision( struct timing *timings, int count, int gap, int zero, float jitter );

/* decision thresholds, CD and DVD (the same values) */
const float CD_LOW_THRESHOLD_FOR_ORIG = -0.1f;
const float DVD_LOW_THRESHOLD_FOR_ORIG = -0.1f;
const int OSX = 10;
const int OS9 = 9;
const float CD_VERY_STRICT_THRESHOLD_FOR_ORIG = 0.25f;
const float DVD_VERY_STRICT_THRESHOLD_FOR_ORIG = 0.25f;
const float CD_STRICT_THRESHOLD_FOR_ORIG = 0.2f;
const float DVD_STRICT_THRESHOLD_FOR_ORIG = 0.2f;
const float CD_NORMAL_THRESHOLD_FOR_ORIG = 0.0f;
const float DVD_NORMAL_THRESHOLD_FOR_ORIG = 0.0f;
const float CD_VERY_LOW_THRESHOLD_FOR_ORIG = -0.15f;
const float DVD_VERY_LOW_THRESHOLD_FOR_ORIG = -0.15f;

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
int *measurement_points = 0;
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

/*
 * Time reads across each section's gaps (90 measurement points per section)
 * until every section's gaps have been covered, or until the timings already
 * separate well enough.
 */
void line_speed_calib( int first, int last )
{
	int ok;
	int i;
	int done;
	int sector;
	int rel;
	int s;
	int p;
	int g;
	int lastGap;
	int p0;
	int p1;
	int firstGap;
	float tSeek;
	float score;
	int gapsize;
	float t;
	int cnt;
	float tExtra;
	int extra;
	float score2;
	unsigned char buf[4096];
	UInt64 t0;
	UInt64 t1;
	int start[4];
	int end[4];
	UInt64 t2;
	UInt64 t3;
	UInt64 t4;
	UInt64 t5;
	int skip;
	int section;

	memset( start, 0, sizeof( start ) );
	memset( end, 0, sizeof( end ) );
	for ( i = 0; i < SectionCount; i++ ) {
		start[i] = 0;
		end[i] = GapCount[i] - 1;
	}
	calib_extra_random_read = 0;
	calib_extra_random_read_failed = 0;
	calib_seek_read = 0;
	calib_seek_read_failed = 0;
	do {
		for ( s = first; s <= last; s++ ) {
			p0 = s * 90;
			p1 = s * 90 + 89;
			firstGap = start[s];
			lastGap = compute_fitting_gaps( s, firstGap, 1 );
			for ( g = firstGap; g <= lastGap; g++ ) {
				CountCalibTimings[s][g] = 0;
			}
			for ( p = p0; p <= p1; p++ ) {
				sector = measurement_points[p] - compute_sectors_used( s, firstGap, lastGap );
				rel = p - p0;
				sector -= rand() % 7;
				if ( calib_readsector_shortcut && ( rel == 30 || rel == 45 || rel == 50 ) ) {
					score = -1.0f;
					if ( rel == 30 ) {
						score = determine_opt_skip( &opt_skip, &opt_section );
						if ( score > SwitchValue_CD_DVD_float( CD_VERY_STRICT_THRESHOLD_FOR_ORIG, DVD_VERY_STRICT_THRESHOLD_FOR_ORIG ) ) {
							break;
						}
					} else if ( rel == 45 ) {
						score = determine_opt_skip( &opt_skip, &opt_section );
						if ( score > SwitchValue_CD_DVD_float( CD_VERY_STRICT_THRESHOLD_FOR_ORIG, DVD_VERY_STRICT_THRESHOLD_FOR_ORIG ) ) {
							break;
						}
					} else if ( rel == 60 ) {
						score = determine_opt_skip( &opt_skip, &opt_section );
						if ( score > SwitchValue_CD_DVD_float( CD_STRICT_THRESHOLD_FOR_ORIG, DVD_STRICT_THRESHOLD_FOR_ORIG ) ) {
							break;
						}
					}
				}
				clock_counter( &t0 );
				ok = read_sector( sector, 0x1000, buf );
				if ( ok == 0 ) {
					count_read_sector_failed++;
				}
				clock_counter( &t1 );
				tSeek = clock_ms( t0, t1, ClockFreq );
				calib_seek_read++;
				if ( tSeek < 1.0f ) {
					calib_seek_read_failed++;
				}
				for ( g = firstGap; g <= lastGap; g++ ) {
					gapsize = ( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[s][g];
					sector += gapsize;
					clock_counter( &t2 );
					ok = read_sector( sector, 0x1000, buf );
					clock_counter( &t3 );
					if ( ok == 0 ) {
						count_read_sector_failed++;
					}
					t = clock_ms( t2, t3, ClockFreq );
					if ( t > EXCESSIVE_READTIME ) {
						count_excessive_readtime++;
					}
					cnt = CountCalibTimings[s][g];
					CalibTimings[s][g][cnt].time = t;
					CalibTimings[s][g][cnt].sector = sector;
					CountCalibTimings[s][g]++;
				}
				if ( rand() % 7 == 0 && !CheckIfDVD() ) {
					extra = rand() % 5 + 9;
					if ( extra != 9 && extra != 13 ) {
						calib_extra_random_read++;
					}
					clock_counter( &t4 );
					ok = read_sector( sector + extra, 0x1000, buf );
					if ( ok == 0 ) {
						count_read_sector_failed++;
					}
					clock_counter( &t5 );
					tExtra = clock_ms( t4, t5, ClockFreq );
					if ( tExtra < 1.0f ) {
						calib_extra_random_read_failed++;
					}
				}
			}
			if ( calib_shortcut ) {
				score2 = determine_opt_skip( &skip, &section );
				if ( score2 > SwitchValue_CD_DVD_float( CD_STRICT_THRESHOLD_FOR_ORIG, DVD_STRICT_THRESHOLD_FOR_ORIG ) ) {
					return;
				}
			}
			start[s] = lastGap + 1;
		}
		done = 1;
		for ( i = first; i <= last; i++ ) {
			if ( start[i] <= end[i] ) {
				done = 0;
				break;
			}
		}
	} while ( !done );
}

/* time reads across the chosen gap at one section's 90 measurement points */
void line_speed_test( int skip, int section )
{
	int ok;
	int p;
	int p0;
	int p1;
	int sector;
	float tGap;
	float tSeek;
	float score;
	float jitter;
	float tExtra;
	int extra;
	unsigned char buf[2048];
	UInt64 t0;
	UInt64 t1;
	UInt64 t2;
	UInt64 t3;
	UInt64 t4;
	UInt64 t5;

	p0 = section * 90;
	p1 = section * 90 + 89;
	CountTestTimings = 0;
	test_extra_random_read = 0;
	test_extra_random_read_failed = 0;
	test_seek_read = 0;
	test_seek_read_failed = 0;
	for ( p = p0; p <= p1; p++ ) {
		if ( test_readsector_shortcut && ( CountTestTimings == 30 || CountTestTimings == 45 || CountTestTimings == 60 ) ) {
			score = -1.0f;
			jitter = CheckIfDVD() ? 0.02f : 0.03f;
			if ( CountTestTimings == 30 ) {
				score = secunda_decision( TestTimings, CountTestTimings, skip, 0, jitter );
				if ( score > SwitchValue_CD_DVD_float( CD_VERY_STRICT_THRESHOLD_FOR_ORIG, DVD_VERY_STRICT_THRESHOLD_FOR_ORIG ) ) {
					break;
				}
			} else if ( CountTestTimings == 45 ) {
				score = secunda_decision( TestTimings, CountTestTimings, opt_skip, 0, jitter );
				if ( score > SwitchValue_CD_DVD_float( CD_VERY_STRICT_THRESHOLD_FOR_ORIG, DVD_VERY_STRICT_THRESHOLD_FOR_ORIG ) ) {
					break;
				}
			} else if ( CountTestTimings == 60 ) {
				score = secunda_decision( TestTimings, CountTestTimings, opt_skip, 0, jitter );
				if ( score > SwitchValue_CD_DVD_float( CD_STRICT_THRESHOLD_FOR_ORIG, DVD_STRICT_THRESHOLD_FOR_ORIG ) ) {
					break;
				}
			}
		}
		sector = measurement_points[p] - skip;
		sector -= rand() % 11;
		clock_counter( &t0 );
		ok = read_sector( sector, 0x800, buf );
		if ( ok == 0 ) {
			count_read_sector_failed++;
		}
		clock_counter( &t1 );
		tSeek = clock_ms( t0, t1, ClockFreq );
		test_seek_read++;
		if ( tSeek < 1.0f ) {
			test_seek_read_failed++;
		}
		sector += skip;
		clock_counter( &t2 );
		ok = read_sector( sector, 0x800, buf );
		clock_counter( &t3 );
		if ( ok == 0 ) {
			count_read_sector_failed++;
		}
		tGap = clock_ms( t2, t3, ClockFreq );
		if ( tGap > EXCESSIVE_READTIME ) {
			count_excessive_readtime++;
		}
		if ( rand() % 7 == 0 && !CheckIfDVD() ) {
			extra = rand() % 5 + 9;
			if ( extra != 9 && extra != 13 ) {
				test_extra_random_read++;
			}
			clock_counter( &t4 );
			ok = read_sector( sector + extra, 0x800, buf );
			if ( ok == 0 ) {
				count_read_sector_failed++;
			}
			clock_counter( &t5 );
			tExtra = clock_ms( t4, t5, ClockFreq );
			if ( tExtra < 1.0f ) {
				test_extra_random_read_failed++;
			}
		}
		TestTimings[CountTestTimings].time = tGap;
		TestTimings[CountTestTimings].sector = sector;
		CountTestTimings++;
	}
}
