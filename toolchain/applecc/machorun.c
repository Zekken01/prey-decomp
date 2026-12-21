/* Run Apple's own i386 cc1/cc1plus (Mach-O, from Xcode 2.4.1) on Linux.
 *
 * Maps the segments of a 32-bit Mach-O executable at their addresses, points
 * its imports at glibc or at the shims below, and jumps to its entry point.
 * Only what GCC 4.0's compiler proper imports is covered. The shims convert
 * the few structures and constants that differ between Darwin 8 and Linux.
 *
 * The program is read from <directory of this binary>/<name of this binary>.macho.
 * Must run as root: the image starts at 0x1000, below vm.mmap_min_addr.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <langinfo.h>
#include <locale.h>
#include <search.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

typedef uint32_t u32;

/* ---- stdio: Darwin's FILE is touched by inline getc/putc, so hand out
   objects of its layout with empty buffers; every access then calls us. */
typedef struct { unsigned char *p; int r, w; short flags, file; char rest[88 - 16]; } DFILE;
static DFILE d_sF[3];
static struct { DFILE *d; FILE *f; } ftab[256];
static int nf;
static FILE *H(DFILE *d) {
    for (int i = 0; i < nf; i++) if (ftab[i].d == d) return ftab[i].f;
    fprintf(stderr, "machorun: unknown FILE %p\n", (void *)d); exit(99);
}
static DFILE *reg(FILE *f, DFILE *d) {
    if (!f) return NULL;
    if (!d) d = calloc(1, sizeof *d);
    d->file = fileno(f); d->flags = 0x10;	/* read/write */
    int i = 0; while (i < nf && ftab[i].d) i++;
    if (i == 256) { fprintf(stderr, "machorun: too many files\n"); exit(99); }
    if (i == nf) nf++;
    ftab[i].d = d; ftab[i].f = f; return d;
}
static DFILE *s_fopen(const char *n, const char *m) { return reg(fopen(n, m), NULL); }
static DFILE *s_fdopen(int fd, const char *m) { return reg(fdopen(fd, m), NULL); }
static DFILE *s_freopen(const char *n, const char *m, DFILE *d) {
    for (int i = 0; i < nf; i++) if (ftab[i].d == d) { ftab[i].f = freopen(n, m, ftab[i].f); return ftab[i].f ? d : NULL; }
    return NULL;
}
static int s_fclose(DFILE *d) {
    FILE *f = H(d);
    for (int i = 0; i < nf; i++) if (ftab[i].d == d) ftab[i].d = NULL;
    return fclose(f);
}
static int s_srget(DFILE *d) { d->r = 0; int c = getc(H(d)); if (c == EOF) d->flags |= 0x20; return c; }
static int s_swbuf(int c, DFILE *d) { d->w = 0; return putc(c, H(d)); }
static int s_putc(int c, DFILE *d) { return putc(c, H(d)); }
static int s_fputs(const char *s, DFILE *d) { return fputs(s, H(d)); }
static char *s_fgets(char *b, int n, DFILE *d) { return fgets(b, n, H(d)); }
static size_t s_fread(void *p, size_t a, size_t b, DFILE *d) { return fread(p, a, b, H(d)); }
static size_t s_fwrite(const void *p, size_t a, size_t b, DFILE *d) { return fwrite(p, a, b, H(d)); }
static int s_fseek(DFILE *d, long o, int w) { return fseek(H(d), o, w); }
static long s_ftell(DFILE *d) { return ftell(H(d)); }
static int s_fflush(DFILE *d) { return fflush(d ? H(d) : NULL); }
static int s_ferror(DFILE *d) { return ferror(H(d)); }
static int s_ungetc(int c, DFILE *d) { return ungetc(c, H(d)); }
static void s_setbuf(DFILE *d, char *b) { (void)d; (void)b; }
static int s_vfprintf(DFILE *d, const char *f, va_list a) { return vfprintf(H(d), f, a); }
static int s_fprintf(DFILE *d, const char *f, ...) { va_list a; va_start(a, f); int r = vfprintf(H(d), f, a); va_end(a); return r; }
static int s_fscanf(DFILE *d, const char *f, ...) { va_list a; va_start(a, f); int r = vfscanf(H(d), f, a); va_end(a); return r; }

/* ---- files */
struct dstat {
    int32_t dev; u32 ino; uint16_t mode, nlink; u32 uid, gid; int32_t rdev;
    int32_t at[2], mt[2], ct[2]; int64_t size, blocks; u32 blksize, flags, gen; int32_t lspare; int64_t qspare[2];
};
static int cvt(int r, const struct stat64 *s, struct dstat *d) {
    if (r) return r;
    memset(d, 0, sizeof *d);
    d->dev = s->st_dev; d->ino = (u32)s->st_ino ^ (u32)(s->st_ino >> 32); d->mode = s->st_mode; d->nlink = s->st_nlink;
    d->uid = s->st_uid; d->gid = s->st_gid; d->rdev = s->st_rdev;
    d->at[0] = s->st_atime; d->mt[0] = s->st_mtime; d->ct[0] = s->st_ctime;
    d->size = s->st_size; d->blocks = s->st_blocks; d->blksize = 4096;
    return 0;
}
static int s_stat(const char *n, struct dstat *d) { struct stat64 s; return cvt(stat64(n, &s), &s, d); }
static int s_fstat(int fd, struct dstat *d) { struct stat64 s; return cvt(fstat64(fd, &s), &s, d); }
static int s_open(const char *n, int f, ...) {
    va_list a; va_start(a, f); int mode = va_arg(a, int); va_end(a);
    int l = f & 3;
    if (f & 0x4) l |= O_NONBLOCK;
    if (f & 0x8) l |= O_APPEND;
    if (f & 0x200) l |= O_CREAT;
    if (f & 0x400) l |= O_TRUNC;
    if (f & 0x800) l |= O_EXCL;
    return open64(n, l, mode);
}
static int64_t s_lseek(int fd, int64_t o, int w) { return lseek64(fd, o, w); }
static void *s_mmap(void *p, size_t n, int prot, int f, int fd, int64_t o) {
    int l = f & 0x13;	/* shared, private, fixed */
    if (f & 0x1000) l |= MAP_ANONYMOUS;
    return mmap64(p, n, prot, l, fd, o);
}
struct ddirent { u32 ino; uint16_t reclen; uint8_t type, namlen; char name[256]; };
static struct ddirent *s_readdir(DIR *d) {
    static struct ddirent r; struct dirent64 *e = readdir64(d);
    if (!e) return NULL;
    r.ino = e->d_ino; r.type = e->d_type; r.reclen = sizeof r;
    strncpy(r.name, e->d_name, 255); r.namlen = strlen(r.name); return &r;
}

/* ---- system */
static int *s_error(void) { return &errno; }
static int s_getrlimit(int r, uint64_t *l) { (void)r; l[0] = l[1] = 0x7fffffffffffffffULL; return 0; }
static int s_setrlimit(int r, const uint64_t *l) { (void)r; (void)l; return 0; }
static int s_getrusage(int w, void *u) { (void)w; memset(u, 0, 72); return 0; }
static int s_sysctl(int *n, u32 c, void *o, size_t *ol, void *nw, size_t nl) {
    (void)n; (void)c; (void)nw; (void)nl;
    if (o && ol && *ol >= 4) { memset(o, 0, *ol); *(u32 *)o = 1u << 30; }	/* 1 GB of memory */
    return 0;
}
static void *s_signal(int s, void *h) { (void)s; (void)h; return NULL; }
static uint64_t s_mach_time(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ULL + t.tv_nsec; }
static int s_timebase(u32 *i) { i[0] = i[1] = 1; return 0; }
static char *s_langinfo(int i) { (void)i; return "US-ASCII"; }
static char *s_setlocale(int c, const char *l) { (void)c; (void)l; return "C"; }
static void nop(void) {}
static int minus1(void) { errno = EINVAL; return -1; }
static size_t s_libiconv(void) { errno = EINVAL; return (size_t)-1; }

/* ---- ctype: Darwin's _RuneLocale */
static struct { char magic[8], enc[32]; void *sg, *sp; int inv; u32 type[256]; int lo[256], up[256]; char rest[256]; } rune;
static void init_rune(void) {
    for (int c = 0; c < 128; c++) {
        u32 t = 0;
        if (isalpha(c)) t |= 0x100;
        if (iscntrl(c)) t |= 0x200;
        if (isdigit(c)) t |= 0x400;
        if (isgraph(c)) t |= 0x800;
        if (islower(c)) t |= 0x1000;
        if (ispunct(c)) t |= 0x2000;
        if (isspace(c)) t |= 0x4000;
        if (isupper(c)) t |= 0x8000;
        if (isxdigit(c)) t |= 0x10000;
        if (c == ' ' || c == '\t') t |= 0x20000;
        if (isprint(c)) t |= 0x40000;
        rune.type[c] = t; rune.lo[c] = tolower(c); rune.up[c] = toupper(c);
    }
}
static int s_maskrune(int c, u32 f) { return c >= 0 && c < 256 ? rune.type[c] & f : 0; }
static int s_tolower(int c) { return c >= 0 && c < 128 ? tolower(c) : c; }

/* ---- dyld: crt1.o asks for a few functions by name; none has work to do */
static int dyld_lookup(const char *n, void **p) { (void)n; *p = (void *)nop; return 1; }

static int zero, v_errno;
extern int64_t __divdi3(int64_t, int64_t), __moddi3(int64_t, int64_t);
extern uint64_t __udivdi3(uint64_t, uint64_t), __umoddi3(uint64_t, uint64_t);
static int s_clzdi2(uint64_t x) { return __builtin_clzll(x); }
static int s_ctzdi2(uint64_t x) { return __builtin_ctzll(x); }

#define S(n) { "_" #n, (void *)n }
static const struct { const char *n; void *p; } syms[] = {
    { "___sF", d_sF }, { "__DefaultRuneLocale", &rune }, { "_errno", &v_errno },
    { "_mach_init_routine", &zero }, { "__cthread_init_routine", &zero },
    { "___keymgr_dwarf2_register_sections", (void *)nop },
    { "___clzdi2", (void *)s_clzdi2 }, { "___ctzdi2", (void *)s_ctzdi2 },
    { "___divdi3", (void *)__divdi3 }, { "___moddi3", (void *)__moddi3 },
    { "___udivdi3", (void *)__udivdi3 }, { "___umoddi3", (void *)__umoddi3 },
    { "___error", (void *)s_error }, { "___maskrune", (void *)s_maskrune }, { "___tolower", (void *)s_tolower },
    { "___srget", (void *)s_srget }, { "___swbuf", (void *)s_swbuf },
    { "_fopen", (void *)s_fopen }, { "_fdopen", (void *)s_fdopen }, { "_freopen", (void *)s_freopen },
    { "_fclose", (void *)s_fclose }, { "_putc", (void *)s_putc }, { "_fputc", (void *)s_putc },
    { "_fputs", (void *)s_fputs }, { "_fgets", (void *)s_fgets }, { "_fread", (void *)s_fread },
    { "_fwrite", (void *)s_fwrite }, { "_fseek", (void *)s_fseek }, { "_ftell", (void *)s_ftell },
    { "_fflush", (void *)s_fflush }, { "_ferror", (void *)s_ferror }, { "_ungetc", (void *)s_ungetc },
    { "_setbuf", (void *)s_setbuf }, { "_vfprintf", (void *)s_vfprintf }, { "_fprintf", (void *)s_fprintf },
    { "_fscanf", (void *)s_fscanf },
    { "_stat", (void *)s_stat }, { "_fstat", (void *)s_fstat }, { "_open", (void *)s_open },
    { "_lseek", (void *)s_lseek }, { "_mmap", (void *)s_mmap }, { "_readdir", (void *)s_readdir },
    { "_getrlimit", (void *)s_getrlimit }, { "_setrlimit", (void *)s_setrlimit }, { "_getrusage", (void *)s_getrusage },
    { "_sysctl", (void *)s_sysctl }, { "_signal", (void *)s_signal },
    { "_mach_absolute_time", (void *)s_mach_time }, { "_mach_timebase_info", (void *)s_timebase },
    { "_nl_langinfo", (void *)s_langinfo }, { "_setlocale", (void *)s_setlocale },
    { "_libiconv", (void *)s_libiconv }, { "_libiconv_open", (void *)minus1 }, { "_libiconv_close", (void *)nop },
    { "_libiconv_set_relocation_prefix", (void *)nop },
    S(abort), S(access), S(asprintf), S(atexit), S(atoi), S(bsearch), S(calloc), S(close), S(closedir), S(_exit), S(exit),
    S(free), S(getcwd), S(getegid), S(getenv), S(geteuid), S(getgid), S(getpagesize), S(getpid), S(gettimeofday),
    S(getuid), S(localtime), S(malloc), S(mbstowcs), S(memchr), S(memcpy), S(memmove), S(memset), S(munmap),
    S(opendir), S(perror), S(printf), S(puts), S(qsort), S(raise), S(read), S(realloc), S(sbrk), S(snprintf), S(sprintf),
    S(sscanf), S(stpcpy), S(strcasecmp), S(strcat), S(strchr), S(strcmp), S(strcpy), S(strcspn), S(strdup), S(strerror),
    S(strncasecmp), S(strncat), S(strncpy), S(strpbrk), S(strrchr), S(strsignal), S(strspn), S(strstr), S(strtoul),
    S(tfind), S(time), S(tsearch), S(unlink), S(vasprintf), S(wcswidth), S(write), S(strlen), S(memcmp),
};

/* ---- loader */
struct seg { u32 cmd, size; char name[16]; u32 vma, vms, off, fsz, maxp, initp, nsect, flags; };
struct sect { char name[16], seg[16]; u32 addr, size, off, align, reloff, nrel, flags, r1, r2; };
struct nl { u32 strx; uint8_t type, sect; int16_t desc; u32 value; };

static void die(const char *m) { fprintf(stderr, "machorun: %s: %s\n", m, strerror(errno)); exit(99); }
static void unbound(const char *n) { fprintf(stderr, "machorun: no binding for %s\n", n); exit(99); }

int main(int argc, char **argv, char **envp) {
    char path[4096]; ssize_t n = readlink("/proc/self/exe", path, sizeof path - 8);
    if (n < 0) die("readlink");
    strcpy(path + n, ".macho");
    int fd = open(path, O_RDONLY); struct stat st;
    if (fd < 0 || fstat(fd, &st)) die(path);
    unsigned char *img = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    u32 *h = (u32 *)img, eip = 0;
    if (h[0] != 0xfeedface || h[1] != 7) die("not a 32-bit i386 Mach-O");
    const u32 *symtab = NULL, *dysym = NULL;
    unsigned char *lc = img + 28;
    for (u32 i = 0; i < h[4]; i++, lc += ((u32 *)lc)[1]) {
        u32 c = ((u32 *)lc)[0];
        if (c == 1) {
            struct seg *s = (struct seg *)lc;
            if (!strcmp(s->name, "__PAGEZERO") || !s->vms) continue;
            void *want = (void *)s->vma;
            if (mmap(want, (s->vms + 4095) & ~4095u, PROT_READ | PROT_WRITE | PROT_EXEC,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED | MAP_NORESERVE, -1, 0) != want) die(s->name);
            memcpy(want, img + s->off, s->fsz);
        } else if (c == 2) symtab = (u32 *)lc;
        else if (c == 11) dysym = (u32 *)lc;
        else if (c == 5) eip = ((u32 *)lc)[4 + 10];
    }
    const struct nl *sy = (void *)(img + symtab[2]); const char *str = (char *)img + symtab[4];
    const u32 *ind = (void *)(img + dysym[14]);
    lc = img + 28;
    for (u32 i = 0; i < h[4]; i++, lc += ((u32 *)lc)[1]) {
        struct seg *s = (struct seg *)lc;
        if (s->cmd != 1) continue;
        struct sect *k = (struct sect *)(s + 1);
        for (u32 j = 0; j < s->nsect; j++, k++) {
            u32 t = k->flags & 0xff, step = t == 8 ? k->r2 : 4;
            if (!strncmp(k->name, "__dyld", 16)) { ((void **)k->addr)[0] = (void *)nop; ((void **)k->addr)[1] = (void *)dyld_lookup; }
            if (t != 6 && t != 7 && t != 8) continue;
            for (u32 a = 0; a + step <= k->size; a += step) {
                u32 x = ind[k->r1 + a / step];
                if (x & 0xc0000000u) continue;
                const char *nm = str + sy[x].strx; void *p = NULL;
                if ((sy[x].type & 0xe) != 0) p = (void *)sy[x].value;
                for (size_t q = 0; !p && q < sizeof syms / sizeof *syms; q++) if (!strcmp(syms[q].n, nm)) p = syms[q].p;
                if (!p) unbound(nm);
                if (t == 8) { unsigned char *z = (void *)(k->addr + a); z[0] = 0xe9; *(u32 *)(z + 1) = (u32)p - (u32)(z + 5); }
                else *(void **)(k->addr + a) = p;
            }
        }
    }
    init_rune();
    reg(stdin, &d_sF[0]); reg(stdout, &d_sF[1]); reg(stderr, &d_sF[2]);
    /* argc, argv, 0, envp, 0, apple[0], 0 on a fresh 64 MB stack */
    size_t ne = 0; while (envp[ne]) ne++;
    char *stk = mmap(NULL, 64 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    u32 *sp = (u32 *)(((uintptr_t)stk + (64 << 20) - 4096 - 4 * (argc + ne + 8)) & ~15u);
    u32 *w = sp; *w++ = argc;
    for (int i = 0; i < argc; i++) *w++ = (u32)argv[i];
    *w++ = 0;
    for (size_t i = 0; i < ne; i++) *w++ = (u32)envp[i];
    *w++ = 0; *w++ = (u32)argv[0]; *w++ = 0;
    __asm__ volatile("movl %0,%%esp; xorl %%ebp,%%ebp; jmp *%1" :: "r"(sp), "r"(eip));
    return 0;
}
