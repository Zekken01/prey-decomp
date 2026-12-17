/*
 * SecuROM for Mac: analysis of the Secunda timings. Sorts and averages the
 * measured read times per gap and turns them into the score secunda.c
 * compares with its thresholds. Decompiled from the __OINK bundle; names
 * from its symbol table.
 */
#include "securom.h"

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
