/* Linux host shim for ld's MIG interface to ProjectBuilder (never used). */
#ifndef LDCOMPAT_MAKE_H
#define LDCOMPAT_MAKE_H
#include <mach/mach.h>
extern kern_return_t make_alert(mach_port_t, int, char *, int, char *, int,
	char *, int, int, char *, int);
#endif
