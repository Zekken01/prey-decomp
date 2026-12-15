/* Linux host shim: no bootstrap server; ld never finds ProjectBuilder. */
#ifndef LDCOMPAT_BOOTSTRAP_H
#define LDCOMPAT_BOOTSTRAP_H
#include <mach/mach.h>
extern mach_port_t bootstrap_port;
extern kern_return_t bootstrap_look_up(mach_port_t, const char *, unsigned int *);
#endif
