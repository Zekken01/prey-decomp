/*
 * SecuROM for Mac: analysis of the Secunda timings. Sorts and averages the
 * measured read times per gap and turns them into the score secunda.c
 * compares with its thresholds. Decompiled from the __OINK bundle; names
 * from its symbol table.
 */
#include "securom.h"
#include <math.h>

#define MIN( a, b ) ( ( a ) < ( b ) ? ( a ) : ( b ) )

float sqr( float x );

/* one timed read (see secunda.c) */
struct timing {
	float time;
	int pos;
	int set;
	char bit;
	int sector;
};

/* a run of reads with similar times (28 bytes) */
struct set {
	int boundary;
	int start;
	int end;
	int count;
	int ones;
	int zeros;
	float lsp;
};

static void ignore( const char *s )
{
	char buf[1028];

	snprintf( buf, sizeof( buf ), "oink" );
}

/* qsort order: by set, then by position */
int compare_measurement_setpos( const void *a, const void *b )
{
	if ( ( (struct timing *)a )->set > ( (struct timing *)b )->set ) {
		return 1;
	}
	if ( ( (struct timing *)a )->set < ( (struct timing *)b )->set ) {
		return -1;
	}
	if ( ( (struct timing *)a )->pos > ( (struct timing *)b )->pos ) {
		return 1;
	}
	if ( ( (struct timing *)a )->pos < ( (struct timing *)b )->pos ) {
		return -1;
	}
	return 0;
}

/* qsort order: by read time */
int compare_measurement_time( const void *a, const void *b )
{
	if ( ( (struct timing *)a )->time > ( (struct timing *)b )->time ) {
		return 1;
	}
	if ( ( (struct timing *)a )->time < ( (struct timing *)b )->time ) {
		return -1;
	}
	return 0;
}

int compare_float( const void *a, const void *b )
{
	if ( *(float *)a > *(float *)b ) {
		return 1;
	}
	if ( *(float *)a < *(float *)b ) {
		return -1;
	}
	return 0;
}

float normalize_measurement( struct timing m, int n )
{
	/* four locals the original allocates but never uses */
	int unused1;
	int unused2;
	int unused3;
	int unused4;

	if ( n <= 0 ) {
		return 0.0f;
	}
	if ( m.time < 1.0f ) {
		return 0.0f;
	}
	return m.time;
}

/*
 * The average read time around one position: up to four neighbours on each
 * side (as many on both sides), dropping the fastest and slowest when there
 * are more than four.
 */
float calc_avg( struct timing *t, int count, int pos )
{
	int before;
	int after;
	int i;
	int n;
	float avg;
	float vals[9];

	before = MIN( pos, 4 );
	after = MIN( count - pos - 1, 4 );
	before = MIN( before, after );
	after = before;
	n = 0;
	for ( i = pos - before; i <= pos + after; i++ ) {
		if ( i >= 0 && i < count ) {
			vals[n++] = t[i].time;
		}
	}
	qsort( vals, n, sizeof( float ), compare_float );
	avg = 0.0f;
	if ( n > 4 ) {
		for ( i = 1; i < n - 1; i++ ) {
			avg += vals[i];
		}
		avg /= n - 2;
	} else {
		for ( i = 0; i < n; i++ ) {
			avg += vals[i];
		}
		avg = avg / n;
	}
	return avg;
}

/*
 * The line speed factor: the slowdown f (0 to 0.099) that, taken out of the
 * reads whose key bit is 1, leaves the smoothest timing curve.
 */
float calc_lsp( struct timing *out, struct timing *t, int n )
{
	int k;
	float bestErr;
	float err;
	float f;
	float best;
	int i;
	float a;
	float b;

	best = 0.0f;
	k = 0;
	bestErr = HUGE_VAL;
	f = 0.0f;
	while ( k <= 99 ) {
		for ( i = 0; i < n; i++ ) {
			out[i].time = t[i].time / (float)( t[i].bit == '1' ? f + 1.0 : 1.0 );
		}
		err = 0.0f;
		for ( i = 0; i < n; i++ ) {
			a = out[i].time;
			if ( i == n - 1 ) {
				b = ( out + i - 1 )->time;
			} else {
				b = ( out + i + 1 )->time;
			}
			err += sqr( a - b );
		}
		err = sqrt( err );
		if ( err < bestErr ) {
			bestErr = err;
			best = f;
		}
		k++;
		f = k * 0.001f;
	}
	return best;
}

/*
 * One set of reads: take the line speed factor out of the reads whose key
 * bit is 1 and see whether each read then looks like a 1 or a 0. Counts how
 * many reads agree with the key, and how many look like a 0.
 */
float analyze_set( struct timing *t, int n, int skip, int *ones, int *zeros, char *text )
{
	int i;
	struct timing *norm;
	struct timing *lsp;
	float ref;
	float scaled;
	char c1;
	char c2;
	int nOnes;
	int nZeros;
	float f;
	float half;
	float avgL;
	float avgN;

	if ( n <= 15 ) {
		return 0.0f;
	}
	norm = malloc( n * sizeof( struct timing ) );
	memcpy( norm, t, n * sizeof( struct timing ) );
	for ( i = 0; i < n; i++ ) {
		norm[i].time = normalize_measurement( t[i], skip );
	}
	lsp = malloc( n * sizeof( struct timing ) );
	memcpy( lsp, norm, n * sizeof( struct timing ) );
	f = calc_lsp( lsp, norm, n );
	half = f / 2.0f;
	for ( i = 0; i < n; i++ ) {
		lsp[i].time = norm[i].time / (float)( norm[i].bit == '1' ? f + 1.0 : 1.0 );
	}
	nOnes = 0;
	nZeros = 0;
	for ( i = 0; i < n; i++ ) {
		avgL = calc_avg( lsp, n, i );
		avgN = calc_avg( norm, n, i );
		ref = avgL;
		scaled = ( f + 1.0f ) * avgL;
		if ( fabsf( scaled - norm[i].time ) < scaled * half ) {
			c1 = '1';
		} else if ( fabsf( ref - norm[i].time ) < ref * half ) {
			c1 = '0';
		} else {
			c1 = 'x';
		}
		ref = avgN;
		if ( fabsf( ref - norm[i].time ) < ref * half ) {
			c2 = '0';
		} else {
			c2 = 'x';
		}
		if ( text ) {
			text[norm[i].pos] = c1;
		}
		if ( norm[i].bit == c1 ) {
			nOnes++;
		}
		if ( c2 == '0' ) {
			nZeros++;
		}
	}
	free( lsp );
	free( norm );
	*ones = nOnes;
	*zeros = nZeros;
	return f;
}

int count_sets( struct set *sets )
{
	int i;

	for ( i = 0; i <= 99; i++ ) {
		if ( sets[i].boundary == 0 && sets[i].count == 0 ) {
			break;
		}
	}
	return i;
}

/*
 * Sort the reads by time and split them into sets wherever the time jumps
 * by more than 5%, then analyse each set of more than 15 reads.
 */
struct set *analyze_secunda_timings( struct timing *t, int n, int skip, char *text )
{
	struct timing *sorted;
	struct timing *byset;
	struct set *sets;
	int nsets;
	int i;
	int j;
	int totalOnes;
	int totalZeros;
	int total;
	int end;
	int start;
	float lsp;

	sorted = malloc( n * sizeof( struct timing ) );
	memcpy( sorted, t, n * sizeof( struct timing ) );
	qsort( sorted, n, sizeof( struct timing ), compare_measurement_time );
	sets = malloc( 100 * sizeof( struct set ) );
	memset( sets, 0, 100 * sizeof( struct set ) );
	nsets = 0;
	for ( i = 1; i < n; i++ ) {
		if ( sorted[i].time > ( sorted + i - 1 )->time * 1.05 ) {
			sets[nsets].boundary = i;
			nsets++;
		}
	}
	for ( i = 0; i < nsets + 1; i++ ) {
		end = i != nsets ? sets[i].boundary : n;
		start = i != 0 ? ( sets + i - 1 )->boundary : 0;
		sets[i].start = start;
		sets[i].end = end;
		sets[i].count = end - start;
		for ( j = start; j < end; j++ ) {
			sorted[j].set = i + 1;
		}
	}
	byset = malloc( n * sizeof( struct timing ) );
	memcpy( byset, sorted, n * sizeof( struct timing ) );
	qsort( byset, n, sizeof( struct timing ), compare_measurement_setpos );
	totalOnes = 0;
	totalZeros = 0;
	total = 0;
	for ( i = 0; i <= nsets; i++ ) {
		if ( sets[i].count > 15 ) {
			lsp = analyze_set( &byset[sets[i].start], sets[i].count, skip, &sets[i].ones, &sets[i].zeros, text );
			sets[i].lsp = lsp;
			totalOnes += sets[i].ones;
			totalZeros += sets[i].zeros;
			total += sets[i].count;
		}
	}
	free( byset );
	free( sorted );
	return sets;
}

/*
 * The score: (reads that agree with the key - reads that look like a 0) /
 * reads, from all sets of more than 16 reads, less 0.1 or 0.2 when the line
 * speed factor of the biggest set is off the expected jitter. Below -1 means
 * there was nothing to score.
 */
float compute_secunda_results( struct set *sets, int *ones, int *zeros, int *total, float *lsp, float jitter, char *text )
{
	int i;
	int nOnes;
	int nZeros;
	int nTotal;
	int all;
	int best;
	int bestCount;
	float score;

	best = 0;
	bestCount = 0;
	all = nTotal = nZeros = nOnes = 0;
	for ( i = 0; i < count_sets( sets ); i++ ) {
		if ( sets[i].count > bestCount ) {
			best = i;
			bestCount = sets[i].count;
		}
		if ( sets[i].count > 16 ) {
			nTotal += sets[i].count;
			nOnes += sets[i].ones;
			nZeros += sets[i].zeros;
		}
		all += sets[i].count;
	}
	*ones = nOnes;
	*zeros = nZeros;
	*total = nTotal;
	*lsp = sets[best].lsp;
	score = -1.0f;
	if ( nTotal <= 0 ) {
		return score;
	}
	if ( *lsp >= jitter + jitter / -2.0 && jitter + jitter / 2.0 >= *lsp ) {
		score = (float)( nOnes - nZeros ) / nTotal;
	} else if ( *lsp >= jitter + jitter * 5.0 / -6.0 && jitter + jitter * 5.0 / 6.0 >= *lsp ) {
		score = (float)( nOnes - nZeros ) / nTotal - 0.1f;
	} else {
		score = (float)( nOnes - nZeros ) / nTotal - 0.2f;
	}
	if ( score < 0.0f && (float)nOnes / nTotal > 0.6 && (float)nZeros / nTotal < 0.6 ) {
		score = 0.1f;
	}
	if ( nOnes < nTotal / 90.0f * 20.0f ) {
		score = -0.99f;
	}
	return score;
}

float secunda_decision( struct timing *t, int count, int skip, char *text, float jitter )
{
	struct set *sets;
	float score;
	int ones;
	int zeros;
	int total;
	float lsp;

	sets = analyze_secunda_timings( t, count, skip, text );
	score = compute_secunda_results( sets, &ones, &zeros, &total, &lsp, jitter, text );
	free( sets );
	return score;
}

/*
 * Key bit for measurement point i: of every ten points the first reads a
 * 0 and the second a 1 (references), the other eight carry a key byte.
 */
int m2kbc( char *code, int i )
{
	if ( i % 10 == 0 ) {
		return '0';
	}
	if ( i % 10 == 1 ) {
		return '1';
	}
	return code[i / 10 * 8 + i % 10 - 2];
}

/*
 * The Mac build leaves the thread priority alone. The bundle's symbol table
 * has this name partly overwritten ("set_my_thread_p" and garbage).
 */
int set_my_thread_priority( void )
{
	return 0;
}

void high_priority( void )
{
}

void low_priority( void )
{
}
