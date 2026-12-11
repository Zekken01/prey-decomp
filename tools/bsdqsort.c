/*
 * BSD qsort for LD_PRELOAD into the Apple GCC cross compiler.
 *
 * GCC 4.0's stack slot partitioning (cfgexpand.c, stack_var_size_cmp) sorts
 * stack variables by size with no tie-break, so the order of equal-size
 * variables depends on the host qsort. Prey was compiled on Mac OS X, whose
 * libc uses the 4.4BSD/FreeBSD qsort (Bentley & McIlroy, "Engineering a Sort
 * Function", 1993) with an insertion sort for small arrays and a switch to
 * insertion sort when a partition pass makes no swaps. glibc's qsort is a
 * stable merge sort, which orders ties differently.
 *
 * Written for this project from the published algorithm.
 *
 * Build: gcc -O2 -shared -fPIC -o bsdqsort.so bsdqsort.c
 */
#include <stddef.h>

typedef int cmp_t(const void *, const void *);

#define MIN(a, b) ((a) < (b) ? (a) : (b))

#define SWAPCODE(TYPE, parmi, parmj, n) {		\
	long i = (n) / sizeof (TYPE);			\
	TYPE *pi = (TYPE *)(parmi);			\
	TYPE *pj = (TYPE *)(parmj);			\
	do {						\
		TYPE t = *pi;				\
		*pi++ = *pj;				\
		*pj++ = t;				\
	} while (--i > 0);				\
}

#define SWAPINIT(a, es) swaptype = ((char *)(a) - (char *)0) % sizeof(long) || \
	(es) % sizeof(long) ? 2 : (es) == sizeof(long) ? 0 : 1;

static inline void swapfunc(char *a, char *b, long n, int swaptype)
{
	if (swaptype <= 1)
		SWAPCODE(long, a, b, n)
	else
		SWAPCODE(char, a, b, n)
}

#define SWAP(a, b)					\
	if (swaptype == 0) {				\
		long t = *(long *)(a);			\
		*(long *)(a) = *(long *)(b);		\
		*(long *)(b) = t;			\
	} else						\
		swapfunc((char *)(a), (char *)(b), es, swaptype)

#define VECSWAP(a, b, n) if ((n) > 0) swapfunc((char *)(a), (char *)(b), (n), swaptype)

static inline char *med3(char *a, char *b, char *c, cmp_t *cmp)
{
	return cmp(a, b) < 0 ?
	    (cmp(b, c) < 0 ? b : (cmp(a, c) < 0 ? c : a))
	    : (cmp(b, c) > 0 ? b : (cmp(a, c) < 0 ? a : c));
}

void qsort(void *a, size_t n, size_t es, cmp_t *cmp)
{
	char *pa, *pb, *pc, *pd, *pl, *pm, *pn;
	long d, r;
	int cmp_result, swaptype, swap_cnt;

loop:
	SWAPINIT(a, es);
	swap_cnt = 0;
	if (n < 7) {
		for (pm = (char *)a + es; pm < (char *)a + n * es; pm += es)
			for (pl = pm; pl > (char *)a && cmp(pl - es, pl) > 0; pl -= es)
				SWAP(pl, pl - es);
		return;
	}
	pm = (char *)a + (n / 2) * es;
	if (n > 7) {
		pl = a;
		pn = (char *)a + (n - 1) * es;
		if (n > 40) {
			d = (n / 8) * es;
			pl = med3(pl, pl + d, pl + 2 * d, cmp);
			pm = med3(pm - d, pm, pm + d, cmp);
			pn = med3(pn - 2 * d, pn - d, pn, cmp);
		}
		pm = med3(pl, pm, pn, cmp);
	}
	SWAP(a, pm);
	pa = pb = (char *)a + es;

	pc = pd = (char *)a + (n - 1) * es;
	for (;;) {
		while (pb <= pc && (cmp_result = cmp(pb, a)) <= 0) {
			if (cmp_result == 0) {
				swap_cnt = 1;
				SWAP(pa, pb);
				pa += es;
			}
			pb += es;
		}
		while (pb <= pc && (cmp_result = cmp(pc, a)) >= 0) {
			if (cmp_result == 0) {
				swap_cnt = 1;
				SWAP(pc, pd);
				pd -= es;
			}
			pc -= es;
		}
		if (pb > pc)
			break;
		SWAP(pb, pc);
		swap_cnt = 1;
		pb += es;
		pc -= es;
	}
	if (swap_cnt == 0) {  /* switch to insertion sort */
		for (pm = (char *)a + es; pm < (char *)a + n * es; pm += es)
			for (pl = pm; pl > (char *)a && cmp(pl - es, pl) > 0; pl -= es)
				SWAP(pl, pl - es);
		return;
	}

	pn = (char *)a + n * es;
	r = MIN(pa - (char *)a, pb - pa);
	VECSWAP(a, pb - r, r);
	r = MIN(pd - pc, pn - pd - (long)es);
	VECSWAP(pb, pn - r, r);
	if ((r = pb - pa) > (long)es)
		qsort(a, r / es, es, cmp);
	if ((r = pd - pc) > (long)es) {
		/* iterate rather than recurse to save stack space */
		a = pn - r;
		n = r / es;
		goto loop;
	}
}
