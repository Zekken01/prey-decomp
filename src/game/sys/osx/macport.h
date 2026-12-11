// MACPORT: helper added for the GCC port (not from Human Head or id).
// MSVC binds temporaries to non-const references; GCC refuses. The Mac binary
// keeps the non-const reference signatures, so call sites wrap the temporary in
// MP_TEMP(...): it binds the temporary to a const reference and casts the const
// away. The temporary still dies at the end of the full expression, exactly as
// with MSVC, and the inline helper compiles to nothing.
#ifndef __MACPORT_H__
#define __MACPORT_H__

template< class T >
inline T &MP_TEMP( const T &t ) { return const_cast< T & >( t ); }

#endif
