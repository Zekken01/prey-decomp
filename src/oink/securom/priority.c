/*
 * SecuROM for Mac: thread priority hooks around the timing reads. Its own
 * object file in the bundle (its symbols form a group of their own after
 * analyze.c's); the file name is ours.
 */
#include "securom.h"

/* The Mac build leaves the thread priority alone. */
static int set_my_thread_priority( void )
{
	return 0;
}

void high_priority( void )
{
}

void low_priority( void )
{
}
