/*
 * SecuROM for Mac: the timing engine ("Secunda"). Measures how long the
 * drive takes to read across the gaps CalcLspModif placed, calibrates the
 * line speed, and decides from the timings whether the disc is original.
 * Decompiled from the __OINK bundle; names from its symbol table. Many of
 * the globals are left over from the Windows code (ASPI, SPTI, NT).
 */
#include "securom.h"

unsigned char *readbuf;
/* one timed read: how long it took and where */
struct timing {
	float time;
	int index;
	int unknown;
	char bit; /* the key bit this measurement checks, '0' or '1' */
	int sector;
};

struct timing ***CalibTimings;
int **CountCalibTimings;
UInt64 ClockFreq;
struct timing *TestTimings;
int CountTestTimings;
int MaxTestTimings;
int **MaxCalibTimings;
/* this file's view of the disc layout: signed block numbers */
#pragma options align=mac68k
struct lspmod {
	int start;
	int end;
	int gap[8];
};
#pragma options align=reset
extern struct lspmod LspModif[4][9];
extern unsigned char key_base[];

char m2kbc( char *code, int i );
void high_priority( void );
void low_priority( void );

/* drive capability flags */
extern unsigned int ActDriveCapsFlags;
/* defined in secheck.c */
extern char *executables_name;
extern int OperatingSystem;
extern char bASPI;
extern char bWindowsNT;
extern short last_val[13];
#define DRIVECAP( n ) ( ( ActDriveCapsFlags >> ( n ) ) & 1 )

/* a SCSI inquiry string, copied whole */
struct str8 { char s[8]; };
struct str16 { char s[16]; };
struct str4 { char s[4]; };


/* the drive's inquiry data (DeviceDescriptor, kept scrambled) */
struct deviceDescriptor {
	struct str8 vendor;
	struct str16 product;
	struct str4 revision;
	char rest[28];
};
extern struct deviceDescriptor DeviceDescriptor;
extern unsigned int CheckFlags;
extern char gbEmulatorDetected;

void GetLocalTimeDirect();
int GetVersionDirect();
void scramble_message_N();
void descramble_message_N();

/* one Secunda record as stored with the disc data (0xf4 bytes) */
struct secundaRecord {
	unsigned int version;
	unsigned int size;
	int skip;
	int count;
	int passCount;
	int failCount;
	float score;
	float avgScore;
	float minScore;
	float maxScore;
	float testTime;
	float avgTestTime;
	float minTestTime;
	float maxTestTime;
	float calibTime;
	unsigned int unknown3c;
	int strictFail;
	int testReadFailed;
	int calibReadFailed;
	int testExcessive;
	int calibExcessive;
	int marker;
	char scrambled58[8];
	unsigned int unknown60;
	struct str8 vendor;
	struct str16 product;
	struct str4 revision;
	int osVersion;
	char scrambled84[4];
	unsigned int checkFlags;
	unsigned int driveCaps;
	unsigned short testReadFailedCount;
	unsigned short testExcessiveCount;
	int calibRandomEmu;
	int testRandomEmu;
	int calibSeekEmu;
	int testSeekEmu;
	int flagged;
	unsigned int unknowna8[2];
	int emulator;
	char scrambledb4[4];
	unsigned int unknownb8[14];
	unsigned int hash;
};
void *analyze_secunda_timings( struct timing *timings, int count, int skip, char *text );
float compute_secunda_results( void *analysis, int *a, int *b, int *c, int *d, float jitter, char *text );

float secunda_decision( struct timing *timings, int count, int gap, int zero, float jitter );

/* decision thresholds, CD and DVD (the same values) */
const float CD_LOW_THRESHOLD_FOR_ORIG = -0.1f;
const float DVD_LOW_THRESHOLD_FOR_ORIG = -0.1f;
const float CD_VERY_STRICT_THRESHOLD_FOR_ORIG = 0.25f;
const float DVD_VERY_STRICT_THRESHOLD_FOR_ORIG = 0.25f;
const float CD_STRICT_THRESHOLD_FOR_ORIG = 0.2f;
const float DVD_STRICT_THRESHOLD_FOR_ORIG = 0.2f;
const float CD_NORMAL_THRESHOLD_FOR_ORIG = 0.0f;
const float DVD_NORMAL_THRESHOLD_FOR_ORIG = 0.0f;
const float CD_VERY_LOW_THRESHOLD_FOR_ORIG = -0.15f;
const float DVD_VERY_LOW_THRESHOLD_FOR_ORIG = -0.15f;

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
unsigned int OFFSET_SECTORS = 150;
float THRESHOLD_FOR_ORIG = 0.0f;
int nBinDataIndex = 0;
int calib_shortcut = 1;
int calib_readsector_shortcut = 1;
int test_readsector_shortcut = 1;
int dummy_reads_shortcut = 0;
int boost_priority = 0;
int count_read_sector_failed = 0;
float EXCESSIVE_READTIME = 350.0f;
int count_excessive_readtime = 0;
int count_measurement_points = -1;
int *measurement_points = 0;
int keybase_code_length = -1;
char *keybase_code = 0;
int SectionCount = 4;
int opt_skip = 0;
int opt_section = 0;
int GapCount[11] SR_NATURAL_ALIGN( 4 ) = { -1, -1, -1, -1 };
int CD_Gaps[4][16] SR_NATURAL_ALIGN( 4 ) = {
	{ 29, 39, 13, 9, 64, 83, 121, 125 },
	{ 29, 39, 13, 9, 64, 83, 121, 125 },
	{ 29, 39, 13, 9, 64, 83, 121, 125 },
	{ 29, 39, 13, 9, 64, 83, 121, 125 }
};
int CD_LongSkipGaps[16] SR_NATURAL_ALIGN( 4 ) = { 83, 121, 125 };
int DVD_Gaps[4][16] SR_NATURAL_ALIGN( 4 ) = {
	{ 16, 32, 64, 160, 128 },
	{ 16, 32, 64, 160, 128 },
	{ 16, 32, 64, 160, 128 },
	{ 16, 32, 64, 160, 128 }
};
int DVD_LongSkipGaps[16] SR_NATURAL_ALIGN( 4 ) = { 16, 32, 64, 160, 128 };
int init = 0x30;

/* the gap tables, one row of up to 16 gaps per section */
typedef int GAPS[4][16];

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

static float SwitchValue_CD_DVD_float( float cd, float dvd )
{
	if ( CheckIfDVD() ) {
		return dvd;
	}
	return cd;
}

static int *SwitchValue_CD_DVD_IntPointer( int *cd, int *dvd )
{
	return CheckIfDVD() ? dvd : cd;
}

static Boolean read_sector( int sector, int size, void *buf )
{
	Boolean ok;

	ok = doRead( readbuf, sector, 1 ) != 0;
	memcpy( buf, readbuf, size );
	return ok;
}

static int compute_gap_count( int section )
{
	int n;

	for ( n = 0; ( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[section][n] > 0; n++ ) {
	}
	return n;
}

static int compute_fitting_gaps( int section, int start, int factor )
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

static int compute_sectors_used( int section, int from, int to )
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
static float determine_opt_skip( int *skip, int *section )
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
static void line_speed_calib( int first, int last )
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
static void line_speed_test( int skip, int section )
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

static float conclude( char *flag )
{
	float result = -1.0f;
	void *analysis;
	int unused = 0;
	float jitter;
	int a;
	int b;
	int c;
	int d;
	char text1[128];
	char text2[128];

	bzero( text1, sizeof( text1 ) );
	bzero( text2, sizeof( text2 ) );
	memset( text1, ' ', 90 );
	memset( text2, ' ', 90 );
	analysis = analyze_secunda_timings( TestTimings, CountTestTimings, opt_skip, text1 );
	jitter = CheckIfDVD() ? 0.02f : 0.03f;
	result = compute_secunda_results( analysis, &a, &b, &c, &d, jitter, text1 );
	*flag = 0;
	memset( text1, 0, sizeof( text1 ) );
	memset( text2, 0, sizeof( text2 ) );
	free( analysis );
	return result;
}

static void free_key_stuff( void )
{
	free( measurement_points );
	measurement_points = 0;
	free( keybase_code );
	keybase_code = 0;
}

/* the measurement points (from the disc layout) and the key as a bit string */
static void init_key_stuff( void )
{
	int s;
	int j;
	int k;
	int n;
	int mask;
	int count;

	count = -1;
	ignore( "te" );
	count = 360;
	measurement_points = malloc( count * 4 );
	n = 0;
	for ( s = 0; s < 4; s++ ) {
		for ( j = 0; j < 9; j++ ) {
			measurement_points[n] = LspModif[s][j].start - OFFSET_SECTORS;
			n++;
			measurement_points[n] = LspModif[s][j].end - OFFSET_SECTORS;
			n++;
			for ( k = 0; k < 8; k++ ) {
				measurement_points[n] = LspModif[s][j].gap[k] - OFFSET_SECTORS;
				n++;
			}
		}
	}
	keybase_code_length = 72;
	keybase_code = malloc( keybase_code_length );
	n = 0;
	for ( s = 0; s < 9; s++ ) {
		mask = 0x80;
		for ( j = 0; j < 8; j++ ) {
			keybase_code[n++] = ( key_base[s] & mask ) ? '1' : '0';
			mask >>= 1;
		}
	}
}

static void free_timing_tables( void )
{
	int s;
	int g;

	free( readbuf );
	free( TestTimings );
	TestTimings = 0;
	for ( s = 0; s < 4; s++ ) {
		for ( g = 0; g < GapCount[s]; g++ ) {
			free( CalibTimings[s][g] );
			CalibTimings[s][g] = 0;
		}
		free( CalibTimings[s] );
		CalibTimings[s] = 0;
		free( CountCalibTimings[s] );
		CountCalibTimings[s] = 0;
		free( MaxCalibTimings[s] );
		MaxCalibTimings[s] = 0;
	}
	free( CalibTimings );
	CalibTimings = 0;
	free( CountCalibTimings );
	CountCalibTimings = 0;
	free( MaxCalibTimings );
	MaxCalibTimings = 0;
}

static int init_timing_tables( void )
{
	int s;
	int i;
	int g;

	readbuf = malloc( 0x1000 );
	MaxCalibTimings = malloc( SectionCount * 4 );
	CountCalibTimings = malloc( SectionCount * 4 );
	CalibTimings = malloc( SectionCount * 4 );
	for ( s = 0; s < 4; s++ ) {
		GapCount[s] = compute_gap_count( s );
		MaxCalibTimings[s] = malloc( GapCount[s] * 4 );
		CountCalibTimings[s] = malloc( GapCount[s] * 4 );
		memset( CountCalibTimings[s], 0, GapCount[s] * sizeof( int ) );
		CalibTimings[s] = malloc( GapCount[s] * 4 );
		for ( g = 0; g < GapCount[s]; g++ ) {
			MaxCalibTimings[s][g] = 90;
			CalibTimings[s][g] = malloc( MaxCalibTimings[s][g] * sizeof( struct timing ) );
			if ( CalibTimings[s][g] == 0 ) {
				return 0;
			}
			memset( CalibTimings[s][g], 0, MaxCalibTimings[s][g] * sizeof( struct timing ) );
			for ( i = 0; i < MaxCalibTimings[s][g]; i++ ) {
				CalibTimings[s][g][i].index = i;
				CalibTimings[s][g][i].bit = m2kbc( keybase_code, i );
			}
		}
	}
	MaxTestTimings = 90;
	CountTestTimings = 0;
	TestTimings = malloc( MaxTestTimings * sizeof( struct timing ) );
	ignore( "te" );
	if ( TestTimings == 0 ) {
		return 0;
	}
	memset( TestTimings, 0, MaxTestTimings * sizeof( struct timing ) );
	for ( i = 0; i < MaxTestTimings; i++ ) {
		TestTimings[i].index = i;
		TestTimings[i].bit = m2kbc( keybase_code, i );
	}
	if ( TestTimings == 0 || CalibTimings == 0 || MaxCalibTimings == 0 || CountCalibTimings == 0 ) {
		return 0;
	}
	return 1;
}

static int init_engine_parameters( void )
{
	boost_priority = 1;
	calib_shortcut = 1;
	calib_readsector_shortcut = 1;
	test_readsector_shortcut = 1;
	return 1;
}

static int init_clock( void )
{
	return 1;
}

/*
 * One Secunda check: calibrate the drive, then time reads at the chosen gap.
 * binData holds four records of 61 words (0xf4 bytes); the first word is the
 * version, the second the size, the third the chosen gap, the last an MD5 of
 * the rest. The results go back into the record.
 */
int CheckSecunda( Boolean strict, int count, unsigned int *binData, char *flag )
{
	struct secundaRecord *rec[4];
	char oldFlag;
	float calibTime;
	float testTime;
	int retry;
	int i;
	unsigned int hash;
	float calibScore;
	float testScore;
	float jitter;
	UInt64 t0;
	UInt64 t1;
	UInt64 t2;
	UInt64 t3;
	unsigned char buf[4096];
	MD5_CTX ctx;

	rec[0] = (struct secundaRecord *)binData;
	rec[1] = (struct secundaRecord *)( binData + 61 );
	rec[2] = (struct secundaRecord *)( binData + 122 );
	rec[3] = (struct secundaRecord *)( binData + 183 );
	nBinDataIndex = count / 67500;
	if ( nBinDataIndex > 3 ) {
		nBinDataIndex = 3;
	}
	nBinDataIndex = 0;
	THRESHOLD_FOR_ORIG = SwitchValue_CD_DVD_float( CD_NORMAL_THRESHOLD_FOR_ORIG, DVD_NORMAL_THRESHOLD_FOR_ORIG );
	if ( DRIVECAP( 0 ) ) {
		register int *ls = SwitchValue_CD_DVD_IntPointer( CD_LongSkipGaps, DVD_LongSkipGaps );
		*(int *)( (char *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) + nBinDataIndex * 64 ) = *ls;
	}
	if ( DRIVECAP( 7 ) ) {
		THRESHOLD_FOR_ORIG = SwitchValue_CD_DVD_float( CD_LOW_THRESHOLD_FOR_ORIG, DVD_LOW_THRESHOLD_FOR_ORIG );
	}
	if ( DRIVECAP( 9 ) ) {
		THRESHOLD_FOR_ORIG = SwitchValue_CD_DVD_float( CD_VERY_LOW_THRESHOLD_FOR_ORIG, DVD_VERY_LOW_THRESHOLD_FOR_ORIG );
	}
	oldFlag = *flag;
	if ( *flag == 0 ) {
		if ( rec[nBinDataIndex]->version == 1 ) {
			if ( rec[nBinDataIndex]->size == 0xf4 ) {
				MD5Init( &ctx );
				MD5Update( &ctx, (unsigned char *)rec[nBinDataIndex], rec[nBinDataIndex]->size - 4 );
				MD5Final( &ctx );
				hash = *(unsigned int *)&ctx.digest[0];
				hash ^= *(unsigned int *)&ctx.digest[4];
				hash ^= *(unsigned int *)&ctx.digest[8];
				hash ^= *(unsigned int *)&ctx.digest[12];
				hash = (unsigned char)( hash >> 24 ) + ( ( ( hash >> 16 ) & 0xff ) << 8 ) + ( ( ( hash >> 8 ) & 0xff ) << 16 ) + ( ( hash & 0xff ) << 24 );
				if ( rec[nBinDataIndex]->hash == hash ) {
					if ( rec[nBinDataIndex]->skip == 0 ) {
						*flag = 1;
					}
				} else {
					*flag = 1;
					memset( rec[nBinDataIndex], 0, 0xf4 );
				}
			} else {
				*flag = 1;
				memset( rec[nBinDataIndex], 0, 0xf4 );
			}
		} else {
			*flag = 1;
			memset( rec[nBinDataIndex], 0, 0xf4 );
		}
	}
	opt_skip = rec[nBinDataIndex]->skip;
	for ( i = 0; (unsigned int)i < 16; i++ ) {
		if ( ( *(GAPS *)SwitchValue_CD_DVD_IntPointer( &CD_Gaps[0][0], &DVD_Gaps[0][0] ) )[nBinDataIndex][i] == opt_skip ) {
			break;
		}
	}
	if ( i == 16 ) {
		*flag = 1;
	}
	if ( init == 0x30 ) {
		init_engine_parameters();
		init_clock();
		init_key_stuff();
		ignore( "te" );
		init_timing_tables();
		ignore( "te" );
		init = 1;
	}
	if ( boost_priority ) {
		high_priority();
	}
	if ( *flag == 1 ) {
		clock_counter( &t0 );
		count_read_sector_failed = 0;
		count_excessive_readtime = 0;
		retry = 1;
		do {
			line_speed_calib( nBinDataIndex, nBinDataIndex );
			calibScore = determine_opt_skip( &opt_skip, &opt_section );
		} while ( !( calibScore > SwitchValue_CD_DVD_float( CD_STRICT_THRESHOLD_FOR_ORIG, DVD_STRICT_THRESHOLD_FOR_ORIG ) ) &&
			( count_read_sector_failed > 0 || count_excessive_readtime > 0 ) && retry-- > 0 );
		clock_counter( &t1 );
		determine_opt_skip( &opt_skip, &opt_section );
		if ( count_read_sector_failed > 0 ) {
			rec[nBinDataIndex]->calibReadFailed++;
		}
		if ( count_excessive_readtime > 0 ) {
			rec[nBinDataIndex]->calibExcessive++;
		}
		calibTime = clock_ms( t0, t1, ClockFreq );
		rec[nBinDataIndex]->calibTime = calibTime;
		if ( !bWindowsNT && !bASPI ) {
			for ( i = 16; i < 1040; i++ ) {
				doRead( buf, i, 1 );
			}
		}
	}
	clock_counter( &t2 );
	count_read_sector_failed = 0;
	count_excessive_readtime = 0;
	retry = 1;
	do {
		jitter = CheckIfDVD() ? 0.02f : 0.03f;
		line_speed_test( opt_skip, nBinDataIndex );
		testScore = secunda_decision( TestTimings, CountTestTimings, opt_skip, 0, jitter );
	} while ( !( testScore > SwitchValue_CD_DVD_float( CD_STRICT_THRESHOLD_FOR_ORIG, DVD_STRICT_THRESHOLD_FOR_ORIG ) ) &&
		( count_read_sector_failed > 0 || count_excessive_readtime > 0 ) && retry-- > 0 );
	clock_counter( &t3 );
	if ( boost_priority ) {
		low_priority();
	}
	rec[nBinDataIndex]->testReadFailedCount = count_read_sector_failed;
	if ( count_read_sector_failed > 0 ) {
		rec[nBinDataIndex]->testReadFailed++;
	}
	rec[nBinDataIndex]->testExcessiveCount = count_excessive_readtime;
	if ( count_excessive_readtime > 0 ) {
		rec[nBinDataIndex]->testExcessive++;
	}
	testTime = clock_ms( t2, t3, ClockFreq );
	rec[nBinDataIndex]->testTime = testTime;
	return 0;
}


/* the measured timings, XORed with their index, for the caller to send on */
struct secundaData {
	unsigned int version;
	unsigned int size;
	int count;
	unsigned int timing[90];
	unsigned int time;
	unsigned int hash;
};

struct secundaData *RecordSecundaData( int *size )
{
	/* GCC names a function's static "rd.<DECL_UID>". The original's number,
	   33692, counts the declarations of headers we do not have (our
	   securom.h stands in for them), so the name is given here. */
	static struct secundaData rd __asm__( "_rd.33692" );
	int i;
	unsigned int hash;
	MD5_CTX ctx;

	memset( &rd, 0, sizeof( rd ) );
	rd.version = 1;
	rd.size = sizeof( rd );
	ignore( "te" );
	*size = sizeof( rd );
	rd.count = CountTestTimings;
	for ( i = 0; i < CountTestTimings; i++ ) {
		ignore( "te" );
		rd.timing[i] = *(unsigned int *)&TestTimings[i].time ^ i;
	}
	GetLocalTimeDirect( &rd.time );
	MD5Init( &ctx );
	MD5Update( &ctx, (unsigned char *)&rd, sizeof( rd ) - 4 );
	MD5Final( &ctx );
	hash = *(unsigned int *)&ctx.digest[0];
	hash ^= *(unsigned int *)&ctx.digest[4];
	hash ^= *(unsigned int *)&ctx.digest[8];
	hash ^= *(unsigned int *)&ctx.digest[12];
	hash = (unsigned char)( hash >> 24 ) + ( ( ( hash >> 16 ) & 0xff ) << 8 ) + ( ( ( hash >> 8 ) & 0xff ) << 16 ) + ( ( hash & 0xff ) << 24 );
	rd.hash = hash;
	return &rd;
}

/* conclude the check and fold the result into the record */
float DecodeSecunda( unsigned int *binData, char *flag )
{
	struct secundaRecord *rec[4];
	unsigned int hash;
	float score;
	char testEmu;
	char calibEmu;
	MD5_CTX ctx;
	char strict = 0;
	char buf[64];

	rec[0] = (struct secundaRecord *)binData;
	rec[1] = (struct secundaRecord *)( binData + 61 );
	rec[2] = (struct secundaRecord *)( binData + 122 );
	rec[3] = (struct secundaRecord *)( binData + 183 );
	score = conclude( &strict );
	if ( init == 1 ) {
		free_timing_tables();
		free_key_stuff();
		init = 0x30;
	}
	ignore( "te" );
	rec[nBinDataIndex]->version = 1;
	rec[nBinDataIndex]->size = 0xf4;
	rec[nBinDataIndex]->score = score;
	scramble_message_N( rec[nBinDataIndex]->scrambled58, 8 );
	*(struct deviceDescriptor *)buf = DeviceDescriptor;
	descramble_message_N( buf, sizeof( struct deviceDescriptor ) );
	memcpy( &rec[nBinDataIndex]->vendor, buf, 8 );
	scramble_message_N( &rec[nBinDataIndex]->vendor, 8 );
	memcpy( &rec[nBinDataIndex]->product, &( (struct deviceDescriptor *)buf )->product, 16 );
	scramble_message_N( &rec[nBinDataIndex]->product, 16 );
	memcpy( &rec[nBinDataIndex]->revision, &( (struct deviceDescriptor *)buf )->revision, 4 );
	scramble_message_N( &rec[nBinDataIndex]->revision, 4 );
	rec[nBinDataIndex]->osVersion = GetVersionDirect();
	scramble_message_N( rec[nBinDataIndex]->scrambled84, 4 );
	scramble_message_N( rec[nBinDataIndex]->scrambledb4, 4 );
	rec[nBinDataIndex]->marker = 1;
	rec[nBinDataIndex]->checkFlags = CheckFlags;
	rec[nBinDataIndex]->driveCaps = ActDriveCapsFlags;
	if ( strict ) {
		rec[nBinDataIndex]->flagged++;
	}
	if ( gbEmulatorDetected ) {
		rec[nBinDataIndex]->emulator++;
	}
	if ( THRESHOLD_FOR_ORIG > score ) {
		rec[nBinDataIndex]->failCount++;
		if ( *flag == 1 ) {
			rec[nBinDataIndex]->strictFail++;
		}
		rec[nBinDataIndex]->skip = 0;
		*flag = 1;
	} else {
		rec[nBinDataIndex]->count++;
		if ( *flag == 1 ) {
			rec[nBinDataIndex]->passCount++;
			rec[nBinDataIndex]->skip = opt_skip;
			if ( rec[nBinDataIndex]->passCount == 1 ) {
				rec[nBinDataIndex]->minScore = rec[nBinDataIndex]->score;
				rec[nBinDataIndex]->maxScore = rec[nBinDataIndex]->score;
			}
			if ( rec[nBinDataIndex]->passCount == 1 ) {
				rec[nBinDataIndex]->minTestTime = rec[nBinDataIndex]->testTime;
				rec[nBinDataIndex]->maxTestTime = rec[nBinDataIndex]->testTime;
			}
		}
		rec[nBinDataIndex]->avgScore = rec[nBinDataIndex]->avgScore * (float)( rec[nBinDataIndex]->count - 1 );
		rec[nBinDataIndex]->avgScore = rec[nBinDataIndex]->avgScore + rec[nBinDataIndex]->score;
		rec[nBinDataIndex]->avgScore = rec[nBinDataIndex]->avgScore / (float)rec[nBinDataIndex]->count;
		rec[nBinDataIndex]->avgTestTime = rec[nBinDataIndex]->avgTestTime * (float)( rec[nBinDataIndex]->count - 1 );
		rec[nBinDataIndex]->avgTestTime = rec[nBinDataIndex]->avgTestTime + rec[nBinDataIndex]->testTime;
		rec[nBinDataIndex]->avgTestTime = rec[nBinDataIndex]->avgTestTime / (float)rec[nBinDataIndex]->count;
		rec[nBinDataIndex]->minScore = rec[nBinDataIndex]->score < rec[nBinDataIndex]->minScore ? rec[nBinDataIndex]->score : rec[nBinDataIndex]->minScore;
		rec[nBinDataIndex]->maxScore = rec[nBinDataIndex]->score < rec[nBinDataIndex]->maxScore ? rec[nBinDataIndex]->maxScore : rec[nBinDataIndex]->score;
		rec[nBinDataIndex]->minTestTime = rec[nBinDataIndex]->testTime < rec[nBinDataIndex]->minTestTime ? rec[nBinDataIndex]->testTime : rec[nBinDataIndex]->minTestTime;
		rec[nBinDataIndex]->maxTestTime = rec[nBinDataIndex]->testTime < rec[nBinDataIndex]->maxTestTime ? rec[nBinDataIndex]->maxTestTime : rec[nBinDataIndex]->testTime;
	}
	calibEmu = calib_extra_random_read / 2 < calib_extra_random_read_failed && calib_extra_random_read > 2;
	testEmu = test_extra_random_read / 2 < test_extra_random_read_failed && test_extra_random_read > 2;
	if ( testEmu || calibEmu ) {
		gbEmulatorDetected = 1;
		if ( calib_extra_random_read / 2 < calib_extra_random_read_failed ) {
			rec[nBinDataIndex]->calibRandomEmu++;
		}
		if ( test_extra_random_read / 2 < test_extra_random_read_failed ) {
			rec[nBinDataIndex]->testRandomEmu++;
		}
	}
	if ( calib_seek_read / 2 < calib_seek_read_failed || test_seek_read / 2 < test_seek_read_failed ) {
		if ( calib_seek_read / 2 < calib_seek_read_failed ) {
			rec[nBinDataIndex]->calibSeekEmu++;
		}
		if ( test_seek_read / 2 < test_seek_read_failed ) {
			rec[nBinDataIndex]->testSeekEmu++;
		}
		gbEmulatorDetected = 1;
	}
	MD5Init( &ctx );
	MD5Update( &ctx, (unsigned char *)rec[nBinDataIndex], rec[nBinDataIndex]->size - 4 );
	MD5Final( &ctx );
	hash = *(unsigned int *)&ctx.digest[0];
	hash ^= *(unsigned int *)&ctx.digest[4];
	hash ^= *(unsigned int *)&ctx.digest[8];
	hash ^= *(unsigned int *)&ctx.digest[12];
	hash = (unsigned char)( hash >> 24 ) + ( ( ( hash >> 16 ) & 0xff ) << 8 ) + ( ( ( hash >> 8 ) & 0xff ) << 16 ) + ( ( hash & 0xff ) << 24 );
	rec[nBinDataIndex]->hash = hash;
	ignore( "te" );
	return score;
}
