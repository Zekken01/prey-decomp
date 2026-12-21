/* Replay GCC 4.0's stack slot assignment (cfgexpand.c: partition_stack_vars and
   expand_stack_vars) and search for an order of the declarations that gives
   wanted offsets.  Driven by tools/slotsolve.py; run with the BSD qsort
   preloaded, because the sort has no tie-break.

   stdin:  n phase frame0 seed iterations blocks hoist
           n lines: size align block movable target (99999 = unknown)
           n lines: count, then the conflicting lower indices
           the parent of every block
   stdout: cost, then the order of the variables, their offsets and their blocks
   With hoist set, a declaration may also move to an enclosing block.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define N 1024
#define UNK 99999
static int n, phase, frame0;
static int vsize[N], valign[N], vblock[N], vmov[N], vtarget[N];
static unsigned char conf0[N][N], conf[N][N];
static int size[N], alignb[N], off[N], rep[N], nxt[N];
static size_t sorted[N];
static int perm[N], best[N], result[N], bestres[N];

static int cmp(const void *a, const void *b) {
	int sa = size[*(const size_t *)a], sb = size[*(const size_t *)b];
	return sa < sb ? -1 : sa > sb ? 1 : 0;
}

/* cost of the order P; offsets by variable left in result[] */
static int sim(const int *p) {
	int i, j, si, sj, k, all = 1, frame = frame0, cost = 0;
	for (i = 0; i < n; i++) {
		size[i] = vsize[p[i]]; alignb[i] = valign[p[i]];
		off[i] = 0; rep[i] = i; nxt[i] = -1; sorted[i] = i;
		for (j = 0; j < n; j++) {
			conf[i][j] = conf0[p[i]][p[j]];
			if (!conf[i][j]) all = 0;
		}
	}
	if (n > 1) {
		qsort(sorted, n, sizeof(size_t), cmp);
		if (!all)
			for (si = 0; si < n; si++) {
				int offset = 0, isize;
				i = sorted[si]; isize = size[i];
				for (sj = si; sj-- > 0; ) {
					int last;
					j = sorted[sj];
					if (rep[j] != j || isize < size[j] || conf[i][j]) continue;
					if (offset & (alignb[j] - 1)) {
						int t = (offset + alignb[j] - 1) & -alignb[j];
						if (isize - (t - offset) < size[j]) continue;
						isize -= t - offset; offset = t;
					}
					for (last = k = j; k != -1; last = k, k = nxt[k]) { off[k] += offset; rep[k] = i; }
					nxt[last] = nxt[i]; nxt[i] = j;
					if (alignb[i] < alignb[j]) alignb[i] = alignb[j];
					for (k = 0; k < n; k++) if (conf[j][k]) conf[i][k] = conf[k][i] = 1;
					offset += size[j]; isize -= size[j];
					if (!isize) break;
				}
			}
	}
	for (si = 0; si < n; si++) {
		i = sorted[si];
		if (rep[i] != i) continue;
		frame -= size[i] + phase; frame &= -alignb[i]; frame += phase;
		for (j = i; j != -1; j = nxt[j]) result[p[j]] = off[j] + frame;
	}
	for (i = 0; i < n; i++) if (vtarget[i] != UNK && result[i] != vtarget[i]) cost++;
	return cost;
}

/* state: an ordered list of variables for every block */
static int nb, parent[N * 8], order[N * 8], nord;	/* order: blocks, outer first */
static int lst[N * 8][64], cnt[N * 8], cap = 64;
static unsigned char orig0[N][N];
static int where[N], home[N], hoists;

static int inside(int b, int a) {	/* b is a or below it */
	while (b != a && b > 1) b = parent[b];
	return b == a;
}

/* list the variables block by block and rebuild the conflicts of hoisted ones */
static int flatten(int *p) {
	int i, j, k, m = 0;
	for (i = 0; i < nord; i++) for (j = 0; j < cnt[order[i]]; j++) p[m++] = lst[order[i]][j];
	hoists = 0;
	for (i = 0; i < n; i++) if (where[i] != home[i]) hoists++;
	memcpy(conf0, orig0, sizeof conf0);
	if (hoists)
		for (i = 0; i < n; i++) if (where[i] != home[i])
			for (k = 0; k < n; k++) if (inside(where[k], where[i]) || inside(where[i], where[k])) conf0[i][k] = conf0[k][i] = 1;
	return m;
}

int main(void) {
	int i, j, c, seed, it, iters, cur, bc, hoist, bestwhere[N];
	if (scanf("%d %d %d %d %d %d %d", &n, &phase, &frame0, &seed, &iters, &nb, &hoist) != 7 || n > N) return 1;
	for (i = 0; i < n; i++) if (scanf("%d %d %d %d %d", vsize+i, valign+i, vblock+i, vmov+i, vtarget+i) != 5) return 1;
	for (i = 0; i < n; i++) {
		orig0[i][i] = 1;
		if (scanf("%d", &c) != 1) return 1;
		while (c--) { if (scanf("%d", &j) != 1) return 1; orig0[i][j] = orig0[j][i] = 1; }
	}
	for (i = 1; i <= nb; i++) if (scanf("%d", parent + i) != 1) return 1;
	/* blocks are numbered in the order they are walked: 0 (no block), 1, 2, ... */
	for (i = 0; i <= nb; i++) order[nord++] = i;
	for (i = 0; i < n; i++) {
		where[i] = home[i] = vblock[i];
		if (cnt[vblock[i]] >= cap) return 1;
		lst[vblock[i]][cnt[vblock[i]]++] = i;
	}
	srand(seed);
	flatten(perm);
	cur = bc = sim(perm) * 10; memcpy(best, perm, sizeof perm); memcpy(bestres, result, sizeof result); memcpy(bestwhere, where, sizeof where);
	fprintf(stderr, "start %d\n", cur / 10);
	for (it = 0; it < iters && bc; it++) {
		double T = 12.0 * (1.0 - (double)it / iters) + 0.5;
		int v = rand() % n, b, from, pos, to, q, tries = 0;
		while (!vmov[v] && tries++ < 4 * N) v = rand() % n;
		if (!vmov[v]) break;
		from = to = where[v];
		if ((hoist || vmov[v] == 2) && rand() % 4 == 0) {	/* to a random block between home and the function */
			int d = 0;
			for (b = home[v]; b > 1; b = parent[b]) d++;
			d = rand() % (d + 1);
			for (to = home[v]; d--; ) to = parent[to];
			if (to < 1 || cnt[to] >= cap) continue;
		}
		if (to == from && cnt[to] < 2) continue;
		for (pos = 0; lst[from][pos] != v; pos++) ;
		for (j = pos; j + 1 < cnt[from]; j++) lst[from][j] = lst[from][j + 1];
		cnt[from]--;
		q = rand() % (cnt[to] + 1);
		for (j = cnt[to]; j > q; j--) lst[to][j] = lst[to][j - 1];
		lst[to][q] = v; cnt[to]++; where[v] = to;
		flatten(perm);
		c = sim(perm) * 10 + hoists;
		if (c <= cur || exp((cur - c) / T) * RAND_MAX > rand()) {
			cur = c;
			if (c < bc) { bc = c; memcpy(best, perm, sizeof perm); memcpy(bestres, result, sizeof result); memcpy(bestwhere, where, sizeof where); }
		} else {	/* undo */
			for (j = q; j + 1 < cnt[to]; j++) lst[to][j] = lst[to][j + 1];
			cnt[to]--;
			for (j = cnt[from]; j > pos; j--) lst[from][j] = lst[from][j - 1];
			lst[from][pos] = v; cnt[from]++; where[v] = from;
		}
	}
	printf("%d\n", bc / 10);
	for (i = 0; i < n; i++) printf("%d ", best[i]);
	printf("\n");
	for (i = 0; i < n; i++) printf("%d ", bestres[i]);
	printf("\n");
	for (i = 0; i < n; i++) printf("%d ", bestwhere[i]);
	printf("\n");
	return 0;
}
