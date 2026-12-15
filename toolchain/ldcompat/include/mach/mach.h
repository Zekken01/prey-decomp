/*
 * Linux host shim for cctools classic ld: the few Mach calls ld and
 * libstuff use (vm_allocate and friends), implemented in ldcompat.c.
 */
#ifndef LDCOMPAT_MACH_MACH_H
#define LDCOMPAT_MACH_MACH_H
#include <sys/types.h>
#include <mach/machine/vm_types.h>
#include <mach/boolean.h>
#include <mach/kern_return.h>
#include <mach/vm_prot.h>
#include <mach/machine.h>
typedef natural_t	mach_port_t;
typedef mach_port_t	task_t;
typedef mach_port_t	host_t;
typedef mach_port_t	port_t;
typedef integer_t	cpu_threadtype_t;
typedef int		mach_msg_type_number_t;
#define MACH_PORT_NULL	0
#define PORT_NULL	0
extern vm_size_t vm_page_size;
extern task_t mach_task_self(void);
#define task_self() mach_task_self()
#define mach_task_self_ mach_task_self()
extern kern_return_t vm_allocate(task_t, vm_address_t *, vm_size_t, boolean_t);
extern kern_return_t vm_deallocate(task_t, vm_address_t, vm_size_t);
extern kern_return_t vm_protect(task_t, vm_address_t, vm_size_t, boolean_t, vm_prot_t);
extern kern_return_t vm_msync(task_t, vm_address_t, vm_size_t, int);
extern kern_return_t map_fd(int, vm_offset_t, vm_offset_t *, boolean_t, vm_size_t);
extern const char *mach_error_string(kern_return_t);
extern void mach_error(const char *, kern_return_t);
extern mach_port_t mach_host_self(void);
extern kern_return_t mach_port_deallocate(task_t, mach_port_t);
/* host_info: always fails here, so ld needs -arch on the command line. */
typedef integer_t *host_info_t;
typedef int host_flavor_t;
struct host_basic_info { integer_t max_cpus, avail_cpus; vm_size_t memory_size;
	cpu_type_t cpu_type; cpu_subtype_t cpu_subtype; };
struct host_sched_info { integer_t min_timeout, min_quantum; };
#define HOST_BASIC_INFO		1
#define HOST_SCHED_INFO		3
#define HOST_BASIC_INFO_COUNT	(sizeof(struct host_basic_info)/sizeof(integer_t))
#define HOST_SCHED_INFO_COUNT	(sizeof(struct host_sched_info)/sizeof(integer_t))
extern kern_return_t host_info(host_t, host_flavor_t, host_info_t, unsigned int *);
#endif
