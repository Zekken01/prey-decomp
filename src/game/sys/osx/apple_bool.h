// MACPORT: reconstructed. The SDK's sys_public.h includes this file on Mac but
// does not ship it, and Doom 3 GPL no longer has it. Judging by its name and by
// what the Windows-built SDK code needs on Mac, it supplied the Win32 boolean
// names that <windows.h> provides on Windows. Content is UNVERIFIED.
#ifndef __APPLE_BOOL_H__
#define __APPLE_BOOL_H__

#ifndef TRUE
#define TRUE	1
#endif
#ifndef FALSE
#define FALSE	0
#endif

// Same definition as <objc/objc.h>, so that Objective-C++ system files agree.
#ifndef OBJC_BOOL_DEFINED
typedef signed char BOOL;
#endif

#endif
