/*
 * SecuROM for Mac: thread priority hooks around the timing reads. Its own
 * object file in the bundle (its symbols form a group of their own after
 * analyze.c's); the file name is ours.
 */
#include "securom.h"

/*
 * The Mac build leaves the thread priority alone. The bundle's symbol table
 * has this name partly overwritten ("set_my_thread_p" and garbage).
 */
/* The name as the bundle's symbol table has it: the last 7 bytes of
   "set_my_thread_priority" are overwritten there. */
static int set_my_thread_priority( void ) __asm__( "_set_my_thread_p\323u\366\254)\266\003" );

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
