/*
 * Linux implementations of the Mach calls cctools classic ld uses.
 * vm_allocate returns zeroed, page-aligned memory, as Mach does.
 */
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <make.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

vm_size_t vm_page_size = 4096;
mach_port_t bootstrap_port = MACH_PORT_NULL;

task_t mach_task_self(void) { return 1; }
mach_port_t mach_host_self(void) { return 2; }
kern_return_t mach_port_deallocate(task_t t, mach_port_t p) { (void)t; (void)p; return KERN_SUCCESS; }

kern_return_t vm_allocate(task_t t, vm_address_t *addr, vm_size_t size, boolean_t anywhere)
{
	void *p;
	(void)t; (void)anywhere;
	if(size == 0){ *addr = 0; return KERN_SUCCESS; }
	p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if(p == MAP_FAILED) return KERN_NO_SPACE;
	*addr = (vm_address_t)p;
	return KERN_SUCCESS;
}

kern_return_t vm_deallocate(task_t t, vm_address_t addr, vm_size_t size)
{
	(void)t;
	if(size == 0) return KERN_SUCCESS;
	return munmap((void *)addr, size) == 0 ? KERN_SUCCESS : KERN_INVALID_ADDRESS;
}

kern_return_t vm_protect(task_t t, vm_address_t addr, vm_size_t size, boolean_t max, vm_prot_t prot)
{
	int p = 0;
	(void)t; (void)max;
	if(prot & VM_PROT_READ) p |= PROT_READ;
	if(prot & VM_PROT_WRITE) p |= PROT_WRITE;
	if(prot & VM_PROT_EXECUTE) p |= PROT_EXEC;
	return mprotect((void *)addr, size, p) == 0 ? KERN_SUCCESS : KERN_PROTECTION_FAILURE;
}

kern_return_t vm_msync(task_t t, vm_address_t addr, vm_size_t size, int flags)
{
	(void)t; (void)addr; (void)size; (void)flags;
	return KERN_SUCCESS;
}

/* map_fd: read the file into fresh memory; ld only reads mapped files. */
kern_return_t map_fd(int fd, vm_offset_t offset, vm_offset_t *va, boolean_t findspace, vm_size_t size)
{
	vm_address_t a;
	ssize_t n;
	vm_size_t done = 0;
	(void)findspace;
	if(vm_allocate(mach_task_self(), &a, size, TRUE) != KERN_SUCCESS) return KERN_NO_SPACE;
	while(done < size){
		n = pread(fd, (char *)a + done, size - done, offset + done);
		if(n <= 0) break;
		done += n;
	}
	*va = a;
	return KERN_SUCCESS;
}

kern_return_t host_info(host_t h, host_flavor_t f, host_info_t i, unsigned int *c)
{
	(void)h; (void)f; (void)i; (void)c;
	return KERN_FAILURE;
}

const char *mach_error_string(kern_return_t r)
{
	static char buf[32];
	snprintf(buf, sizeof(buf), "Mach error %d", r);
	return buf;
}

void mach_error(const char *s, kern_return_t r) { fprintf(stderr, "%s %s\n", s, mach_error_string(r)); }

kern_return_t bootstrap_look_up(mach_port_t bp, const char *name, unsigned int *port)
{
	(void)bp; (void)name; *port = 0;
	return KERN_FAILURE;
}

kern_return_t make_alert(mach_port_t p, int e, char *fn, int fnl, char *f, int fl,
	char *d, int dl, int line, char *m, int ml)
{
	(void)p; (void)e; (void)fn; (void)fnl; (void)f; (void)fl; (void)d; (void)dl; (void)line; (void)m; (void)ml;
	return KERN_SUCCESS;
}

/*
 * dyld lookups ld's uuid.c makes for uuid_generate_random(). Reporting the
 * symbol as undefined makes ld read /dev/urandom instead.
 */
int NSIsSymbolNameDefined(const char *name) { (void)name; return 0; }
void *NSLookupAndBindSymbol(const char *name) { (void)name; return NULL; }
void *NSAddressOfSymbol(void *symbol) { (void)symbol; return NULL; }
