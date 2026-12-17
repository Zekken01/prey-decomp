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
