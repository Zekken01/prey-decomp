/* Linux host shim for cctools classic ld: Mach VM types (32-bit host build). */
#ifndef LDCOMPAT_MACH_MACHINE_VM_TYPES_H
#define LDCOMPAT_MACH_MACHINE_VM_TYPES_H
#include <stdint.h>
typedef unsigned int	natural_t;
typedef int		integer_t;
typedef uintptr_t	vm_offset_t;
typedef uintptr_t	vm_size_t;
typedef uintptr_t	vm_address_t;
typedef vm_offset_t	pointer_t;
typedef uint64_t	mach_vm_address_t;
typedef uint64_t	mach_vm_size_t;
#endif
