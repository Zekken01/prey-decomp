/* Forced include for the Linux build of cctools classic ld. */
#ifndef LDCOMPAT_PRE_H
#define LDCOMPAT_PRE_H
#include <stddef.h>
#define __private_extern__ __attribute__((visibility("hidden"))) extern
#endif
