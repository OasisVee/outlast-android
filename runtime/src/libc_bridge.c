/*
 * libc_bridge.c - Clean-room Linux x86-64 glibc/libm/pthread/socket/zlib/C++ ABI
 * bridge for Outlast Lazy JIT (works on Linux x86-64 host and Android ARM64 Bionic).
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "ol.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>
#include <zlib.h>

/* From fmt_sysv.c */
extern void ol_imp_printf(SeCpu *c);
extern void ol_imp_printf_chk(SeCpu *c);
extern void ol_imp_fprintf(SeCpu *c);
extern void ol_imp_sprintf(SeCpu *c);
extern void ol_imp_snprintf(SeCpu *c);
extern void ol_imp_vsprintf(SeCpu *c);
extern void ol_imp_vsnprintf(SeCpu *c);
extern void ol_imp_vswprintf(SeCpu *c);
extern void ol_imp_sscanf(SeCpu *c);
extern void ol_imp_swscanf(SeCpu *c);

/* ---- CRT startup & C++ ABI ---- */
typedef struct { uint64_t fn, arg, dso; } atexit_ent_t;
static atexit_ent_t g_atexit[2048];
static int g_natexit;
static pthread_mutex_t g_atexit_mu = PTHREAD_MUTEX_INITIALIZER;

static void imp_cxa_atexit(SeCpu *c)
{
    pthread_mutex_lock(&g_atexit_mu);
    if (g_natexit < 2048) {
        g_atexit[g_natexit].fn = A(0);
        g_atexit[g_natexit].arg = A(1);
        g_atexit[g_natexit].dso = A(2);
        g_natexit++;
    }
    pthread_mutex_unlock(&g_atexit_mu);
    RET(0);
}

static void imp_libc_start_main(SeCpu *c)
{
    /* __libc_start_main(main, argc, ubp_av, init, fini, rtld_fini, stack_end) */
    uint64_t main_va = A(0);
    int argc = AI(1);
    uint64_t argv_va = A(2);
    uint64_t init_va = A(3);
    static char *empty_env[1] = { NULL };
    uint64_t envp_va = (uint64_t)(uintptr_t)empty_env;

    if (init_va) {
        ol_log("[crt] running __libc_csu_init at %#llx", (unsigned long long)init_va);
        ol_call(c, init_va, 3, (uint64_t)argc, argv_va, envp_va);
    }
    ol_log("[crt] calling main at %#llx (argc=%d)", (unsigned long long)main_va, argc);
    uint64_t rc = ol_call(c, main_va, 3, (uint64_t)argc, argv_va, envp_va);
    ol_log("[crt] main returned %d", (int)rc);
    _exit((int)rc);
}

static pthread_mutex_t g_guard_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_guard_cv = PTHREAD_COND_INITIALIZER;
/* Itanium C++ ABI guard: byte 0 = initialized, byte 1 = init-in-progress.
 * Release g_guard_mu before returning 1 so nested static initializers never self-deadlock! */
static void imp_cxa_guard_acquire(SeCpu *c)
{
    uint8_t *g = (uint8_t *)AP(0);
    if (__atomic_load_n(g, __ATOMIC_ACQUIRE) != 0) RET(0);
    pthread_mutex_lock(&g_guard_mu);
    while (g[0] == 0 && g[1] != 0) {
        pthread_cond_wait(&g_guard_cv, &g_guard_mu);
    }
    int do_init = 0;
    if (g[0] == 0) {
        g[1] = 1;
        do_init = 1;
    }
    pthread_mutex_unlock(&g_guard_mu);
    RET(do_init);
}
static void imp_cxa_guard_release(SeCpu *c)
{
    uint8_t *g = (uint8_t *)AP(0);
    pthread_mutex_lock(&g_guard_mu);
    __atomic_store_n(g, 1, __ATOMIC_RELEASE);
    g[1] = 0;
    pthread_cond_broadcast(&g_guard_cv);
    pthread_mutex_unlock(&g_guard_mu);
    RETV();
}
static void imp_cxa_guard_abort(SeCpu *c)
{
    uint8_t *g = (uint8_t *)AP(0);
    pthread_mutex_lock(&g_guard_mu);
    g[1] = 0;
    pthread_cond_broadcast(&g_guard_cv);
    pthread_mutex_unlock(&g_guard_mu);
    RETV();
}
static void imp_cxa_pure_virtual(SeCpu *c) { ol_fatal(c, "pure virtual method called"); }
static void imp_cxa_begin_catch(SeCpu *c)  { RET(A(0)); }
static void imp_cxa_end_catch(SeCpu *c)    { RETV(); }
static void imp_cxa_call_unexpected(SeCpu *c) { ol_fatal(c, "__cxa_call_unexpected"); }
static void imp_unwind_resume(SeCpu *c)    { ol_fatal(c, "_Unwind_Resume"); }
static void imp_gxx_personality(SeCpu *c)  { RET(0); }

/* ---- Memory & C++ new/delete ---- */
static void imp_malloc(SeCpu *c)  { RET((uint64_t)(uintptr_t)malloc((size_t)A(0))); }
static void imp_calloc(SeCpu *c)  { RET((uint64_t)(uintptr_t)calloc((size_t)A(0), (size_t)A(1))); }
static void imp_realloc(SeCpu *c) { RET((uint64_t)(uintptr_t)realloc(AP(0), (size_t)A(1))); }
static void imp_free(SeCpu *c)    { free(AP(0)); RETV(); }
static void imp_new(SeCpu *c)     { size_t n = (size_t)A(0); RET((uint64_t)(uintptr_t)malloc(n ? n : 1)); }
static void imp_delete(SeCpu *c)  { free(AP(0)); RETV(); }

static void imp_memcpy(SeCpu *c)  { RET((uint64_t)(uintptr_t)memcpy(AP(0), AP(1), (size_t)A(2))); }
static void imp_memmove(SeCpu *c) { RET((uint64_t)(uintptr_t)memmove(AP(0), AP(1), (size_t)A(2))); }
static void imp_memset(SeCpu *c)  { RET((uint64_t)(uintptr_t)memset(AP(0), AI(1), (size_t)A(2))); }
static void imp_memcmp(SeCpu *c)  { RET((int64_t)memcmp(AP(0), AP(1), (size_t)A(2))); }
static void imp_memcpy_chk(SeCpu *c) { RET((uint64_t)(uintptr_t)memcpy(AP(0), AP(1), (size_t)A(2))); }

/* ---- Strings & Wide Strings (Linux x86-64 and Android ARM64 both use 4-byte UTF-32 wchar_t) ---- */
static void imp_strlen(SeCpu *c)      { RET(strlen(AS(0))); }
static void imp_strcmp(SeCpu *c)      { RET((int64_t)strcmp(AS(0), AS(1))); }
static void imp_strncmp(SeCpu *c)     { RET((int64_t)strncmp(AS(0), AS(1), (size_t)A(2))); }
static void imp_strcasecmp(SeCpu *c)  { RET((int64_t)strcasecmp(AS(0), AS(1))); }
static void imp_strncasecmp(SeCpu *c) { RET((int64_t)strncasecmp(AS(0), AS(1), (size_t)A(2))); }
static void imp_strcpy(SeCpu *c)      { RET((uint64_t)(uintptr_t)strcpy((char *)AP(0), AS(1))); }
static void imp_strncpy(SeCpu *c)     { RET((uint64_t)(uintptr_t)strncpy((char *)AP(0), AS(1), (size_t)A(2))); }
static void imp_strncpy_chk(SeCpu *c) { RET((uint64_t)(uintptr_t)strncpy((char *)AP(0), AS(1), (size_t)A(2))); }
static void imp_strcat(SeCpu *c)      { RET((uint64_t)(uintptr_t)strcat((char *)AP(0), AS(1))); }
static void imp_strncat(SeCpu *c)     { RET((uint64_t)(uintptr_t)strncat((char *)AP(0), AS(1), (size_t)A(2))); }
static void imp_strchr(SeCpu *c)      { RET((uint64_t)(uintptr_t)strchr(AS(0), AI(1))); }
static void imp_strrchr(SeCpu *c)     { RET((uint64_t)(uintptr_t)strrchr(AS(0), AI(1))); }
static void imp_strstr(SeCpu *c)      { RET((uint64_t)(uintptr_t)strstr(AS(0), AS(1))); }
static void imp_strspn(SeCpu *c)      { RET(strspn(AS(0), AS(1))); }
static void imp_strcspn(SeCpu *c)     { RET(strcspn(AS(0), AS(1))); }
static void imp_strdup(SeCpu *c)      { RET((uint64_t)(uintptr_t)strdup(AS(0))); }
static void imp_strerror(SeCpu *c)    { RET((uint64_t)(uintptr_t)strerror(AI(0))); }
static void imp_strtol(SeCpu *c)      { RET((uint64_t)strtol(AS(0), (char **)AP(1), AI(2))); }
static void imp_strtoul(SeCpu *c)     { RET((uint64_t)strtoul(AS(0), (char **)AP(1), AI(2))); }
static void imp_strtoull(SeCpu *c)    { RET((uint64_t)strtoull(AS(0), (char **)AP(1), AI(2))); }
static void imp_strtod(SeCpu *c)      { RETD(strtod(AS(0), (char **)AP(1))); }

static void imp_wcslen(SeCpu *c)      { RET(wcslen((const wchar_t *)AP(0))); }
static void imp_wcscmp(SeCpu *c)      { RET((int64_t)wcscmp((const wchar_t *)AP(0), (const wchar_t *)AP(1))); }
static void imp_wcsncmp(SeCpu *c)     { RET((int64_t)wcsncmp((const wchar_t *)AP(0), (const wchar_t *)AP(1), (size_t)A(2))); }
static void imp_wcscasecmp(SeCpu *c)  { RET((int64_t)wcscasecmp((const wchar_t *)AP(0), (const wchar_t *)AP(1))); }
static void imp_wcscoll(SeCpu *c)     { RET((int64_t)wcscoll((const wchar_t *)AP(0), (const wchar_t *)AP(1))); }
static void imp_wcscpy(SeCpu *c)      { RET((uint64_t)(uintptr_t)wcscpy((wchar_t *)AP(0), (const wchar_t *)AP(1))); }
static void imp_wcsncpy(SeCpu *c)     { RET((uint64_t)(uintptr_t)wcsncpy((wchar_t *)AP(0), (const wchar_t *)AP(1), (size_t)A(2))); }
static void imp_wcscat(SeCpu *c)      { RET((uint64_t)(uintptr_t)wcscat((wchar_t *)AP(0), (const wchar_t *)AP(1))); }
static void imp_wcschr(SeCpu *c)      { RET((uint64_t)(uintptr_t)wcschr((const wchar_t *)AP(0), (wchar_t)AI(1))); }
static void imp_wcsrchr(SeCpu *c)     { RET((uint64_t)(uintptr_t)wcsrchr((const wchar_t *)AP(0), (wchar_t)AI(1))); }
static void imp_wcsstr(SeCpu *c)      { RET((uint64_t)(uintptr_t)wcsstr((const wchar_t *)AP(0), (const wchar_t *)AP(1))); }
static void imp_wcstod(SeCpu *c)      { RETD(wcstod((const wchar_t *)AP(0), (wchar_t **)AP(1))); }
static void imp_wcstoul(SeCpu *c)     { RET((uint64_t)wcstoul((const wchar_t *)AP(0), (wchar_t **)AP(1), AI(2))); }
static void imp_wcstoull(SeCpu *c)    { RET((uint64_t)wcstoull((const wchar_t *)AP(0), (wchar_t **)AP(1), AI(2))); }
static void imp_wcstombs(SeCpu *c)    { RET(wcstombs((char *)AP(0), (const wchar_t *)AP(1), (size_t)A(2))); }

static void imp_isalpha(SeCpu *c)  { RET(isalpha(AI(0))); }
static void imp_isspace(SeCpu *c)  { RET(isspace(AI(0))); }
static void imp_isxdigit(SeCpu *c) { RET(isxdigit(AI(0))); }
static void imp_iswpunct(SeCpu *c) { RET(iswpunct((wint_t)AU(0))); }
static void imp_toupper(SeCpu *c)  { RET(toupper(AI(0))); }
static void imp_towupper(SeCpu *c) { RET(towupper((wint_t)AU(0))); }
static void imp_setlocale(SeCpu *c)  { RET((uint64_t)(uintptr_t)setlocale(AI(0), AS(1))); }
static void imp_localeconv(SeCpu *c) { RET((uint64_t)(uintptr_t)localeconv()); }

/* ---- Math ---- */
static void imp_sin(SeCpu *c)    { RETD(sin(AD(0))); }
static void imp_sinf(SeCpu *c)   { RETF(sinf(AF(0))); }
static void imp_cos(SeCpu *c)    { RETD(cos(AD(0))); }
static void imp_cosf(SeCpu *c)   { RETF(cosf(AF(0))); }
static void imp_tan(SeCpu *c)    { RETD(tan(AD(0))); }
static void imp_tanf(SeCpu *c)   { RETF(tanf(AF(0))); }
static void imp_asin(SeCpu *c)   { RETD(asin(AD(0))); }
static void imp_asinf(SeCpu *c)  { RETF(asinf(AF(0))); }
static void imp_acos(SeCpu *c)   { RETD(acos(AD(0))); }
static void imp_acosf(SeCpu *c)  { RETF(acosf(AF(0))); }
static void imp_atan(SeCpu *c)   { RETD(atan(AD(0))); }
static void imp_atanf(SeCpu *c)  { RETF(atanf(AF(0))); }
static void imp_atan2(SeCpu *c)  { RETD(atan2(AD(0), AD(1))); }
static void imp_atan2f(SeCpu *c) { RETF(atan2f(AF(0), AF(1))); }
static void imp_exp(SeCpu *c)    { RETD(exp(AD(0))); }
static void imp_expf(SeCpu *c)   { RETF(expf(AF(0))); }
static void imp_log(SeCpu *c)    { RETD(log(AD(0))); }
static void imp_logf(SeCpu *c)   { RETF(logf(AF(0))); }
static void imp_log10(SeCpu *c)  { RETD(log10(AD(0))); }
static void imp_log10f(SeCpu *c) { RETF(log10f(AF(0))); }
static void imp_pow(SeCpu *c)    { RETD(pow(AD(0), AD(1))); }
static void imp_powf(SeCpu *c)   { RETF(powf(AF(0), AF(1))); }
static void imp_sqrt(SeCpu *c)   { RETD(sqrt(AD(0))); }
static void imp_sqrtf(SeCpu *c)  { RETF(sqrtf(AF(0))); }
static void imp_cbrtf(SeCpu *c)  { RETF(cbrtf(AF(0))); }
static void imp_ceilf(SeCpu *c)  { RETF(ceilf(AF(0))); }
static void imp_floor(SeCpu *c)  { RETD(floor(AD(0))); }
static void imp_floorf(SeCpu *c) { RETF(floorf(AF(0))); }
static void imp_roundf(SeCpu *c) { RETF(roundf(AF(0))); }
static void imp_fmod(SeCpu *c)   { RETD(fmod(AD(0), AD(1))); }
static void imp_frexp(SeCpu *c)  { RETD(frexp(AD(0), (int *)AP(0))); }
static void imp_ldexp(SeCpu *c)  { RETD(ldexp(AD(0), AI(0))); }
static void imp_modf(SeCpu *c)   { RETD(modf(AD(0), (double *)AP(0))); }
static void imp_sincos(SeCpu *c) {
    double s = sin(AD(0)), co = cos(AD(0));
    if (AP(0)) *(double *)AP(0) = s;
    if (AP(1)) *(double *)AP(1) = co;
    RETV();
}
static void imp_sincosf(SeCpu *c) {
    float s = sinf(AF(0)), co = cosf(AF(0));
    if (AP(0)) *(float *)AP(0) = s;
    if (AP(1)) *(float *)AP(1) = co;
    RETV();
}
static void imp_finitef(SeCpu *c) { RET(isfinite(AF(0)) ? 1 : 0); }
static void imp_isinff(SeCpu *c)  { RET(isinf(AF(0)) ? (AF(0) < 0 ? -1 : 1) : 0); }
static void imp_isnanf(SeCpu *c)  { RET(isnan(AF(0)) ? 1 : 0); }

/* ---- Files, stdio, POSIX I/O & glibc x86-64 stat translation ---- */
typedef struct {
    uint64_t st_dev;
    uint64_t st_ino;
    uint64_t st_nlink;
    uint32_t st_mode;
    uint32_t st_uid;
    uint32_t st_gid;
    uint32_t __pad0;
    uint64_t st_rdev;
    int64_t  st_size;
    int64_t  st_blksize;
    int64_t  st_blocks;
    int64_t  st_atim_sec, st_atim_nsec;
    int64_t  st_mtim_sec, st_mtim_nsec;
    int64_t  st_ctim_sec, st_ctim_nsec;
    int64_t  __reserved[3];
} glibc_stat64_t;

_Static_assert(sizeof(glibc_stat64_t) == 144, "glibc x86-64 struct stat must be 144 bytes");

static void copy_stat_to_glibc(glibc_stat64_t *dst, const struct stat *src)
{
    memset(dst, 0, sizeof *dst);
    dst->st_dev = (uint64_t)src->st_dev;
    dst->st_ino = (uint64_t)src->st_ino;
    dst->st_nlink = (uint64_t)src->st_nlink;
    dst->st_mode = (uint32_t)src->st_mode;
    dst->st_uid = (uint32_t)src->st_uid;
    dst->st_gid = (uint32_t)src->st_gid;
    dst->st_rdev = (uint64_t)src->st_rdev;
    dst->st_size = (int64_t)src->st_size;
    dst->st_blksize = (int64_t)src->st_blksize;
    dst->st_blocks = (int64_t)src->st_blocks;
    dst->st_atim_sec  = (int64_t)src->st_atim.tv_sec;
    dst->st_atim_nsec = (int64_t)src->st_atim.tv_nsec;
    dst->st_mtim_sec  = (int64_t)src->st_mtim.tv_sec;
    dst->st_mtim_nsec = (int64_t)src->st_mtim.tv_nsec;
    dst->st_ctim_sec  = (int64_t)src->st_ctim.tv_sec;
    dst->st_ctim_nsec = (int64_t)src->st_ctim.tv_nsec;
}

static int translate_open_flags(int x86_flags)
{
    int f = x86_flags & 3; /* O_RDONLY / O_WRONLY / O_RDWR */
    if (x86_flags & 0100)      f |= O_CREAT;
    if (x86_flags & 0200)      f |= O_EXCL;
    if (x86_flags & 0400)      f |= O_NOCTTY;
    if (x86_flags & 01000)     f |= O_TRUNC;
    if (x86_flags & 02000)     f |= O_APPEND;
    if (x86_flags & 04000)     f |= O_NONBLOCK;
    if (x86_flags & 0200000)   f |= O_DIRECTORY;
    if (x86_flags & 0400000)   f |= O_NOFOLLOW;
    if (x86_flags & 02000000)  f |= O_CLOEXEC;
    return f;
}

static void imp_xstat(SeCpu *c)
{
    struct stat st;
    int r = stat(AS(1), &st);
    if (r == 0 && AP(2)) copy_stat_to_glibc((glibc_stat64_t *)AP(2), &st);
    RET((int64_t)r);
}
static void imp_fxstat(SeCpu *c)
{
    struct stat st;
    int r = fstat(AI(1), &st);
    if (r == 0 && AP(2)) copy_stat_to_glibc((glibc_stat64_t *)AP(2), &st);
    RET((int64_t)r);
}

static void imp_fopen(SeCpu *c)   { RET((uint64_t)(uintptr_t)fopen(AS(0), AS(1))); }
static void imp_fclose(SeCpu *c)  { RET((int64_t)fclose((FILE *)AP(0))); }
static void imp_fread(SeCpu *c)   { RET(fread(AP(0), (size_t)A(1), (size_t)A(2), (FILE *)AP(3))); }
static void imp_fwrite(SeCpu *c)  { RET(fwrite(AP(0), (size_t)A(1), (size_t)A(2), (FILE *)AP(3))); }
static void imp_fseek(SeCpu *c)   { RET((int64_t)fseek((FILE *)AP(0), (long)AL(1), AI(2))); }
static void imp_ftell(SeCpu *c)   { RET((int64_t)ftell((FILE *)AP(0))); }
static void imp_fsetpos(SeCpu *c) {
    /* glibc fpos_t starts with int64_t __pos */
    int64_t pos = 0;
    if (AP(1)) memcpy(&pos, AP(1), 8);
    RET((int64_t)fseeko((FILE *)AP(0), (off_t)pos, SEEK_SET));
}
static void imp_fgets(SeCpu *c)   { RET((uint64_t)(uintptr_t)fgets((char *)AP(0), AI(1), (FILE *)AP(2))); }
static void imp_fputc(SeCpu *c)   { RET((int64_t)fputc(AI(0), (FILE *)AP(1))); }
static void imp_fflush(SeCpu *c)  { RET((int64_t)fflush((FILE *)AP(0))); }
static void imp_rewind(SeCpu *c)  { rewind((FILE *)AP(0)); RETV(); }
static void imp_tmpfile(SeCpu *c)
{
#ifdef __ANDROID__
    char tmpl[1200];
    snprintf(tmpl, sizeof tmpl, "%s/ol_tmp_XXXXXX", ol_userdir[0] ? ol_userdir : "/data/local/tmp");
    int fd = mkstemp(tmpl);
    if (fd < 0) RET(0);
    unlink(tmpl);
    FILE *f = fdopen(fd, "w+b");
    if (!f) { close(fd); RET(0); }
    RET((uint64_t)(uintptr_t)f);
#else
    RET((uint64_t)(uintptr_t)tmpfile());
#endif
}
static void imp_puts(SeCpu *c)    { RET((int64_t)puts(AS(0))); }

static void imp_open(SeCpu *c)
{
    int fl = translate_open_flags(AI(1));
    int r = (fl & O_CREAT) ? open(AS(0), fl, (mode_t)AU(2)) : open(AS(0), fl);
    RET((int64_t)r);
}
static void imp_close(SeCpu *c)   { RET((int64_t)close(AI(0))); }
static void imp_read(SeCpu *c)    { RET((int64_t)read(AI(0), AP(1), (size_t)A(2))); }
static void imp_write(SeCpu *c)   { RET((int64_t)write(AI(0), AP(1), (size_t)A(2))); }
static void imp_lseek(SeCpu *c)   { RET((int64_t)lseek(AI(0), (off_t)AL(1), AI(2))); }
static void imp_access(SeCpu *c)  { RET((int64_t)access(AS(0), AI(1))); }
static void imp_unlink(SeCpu *c)  { RET((int64_t)unlink(AS(0))); }
static void imp_rename(SeCpu *c)  { RET((int64_t)rename(AS(0), AS(1))); }
static void imp_mkdir(SeCpu *c)   { RET((int64_t)mkdir(AS(0), (mode_t)AU(1))); }
static void imp_rmdir(SeCpu *c)   { RET((int64_t)rmdir(AS(0))); }
static void imp_chdir(SeCpu *c)   { RET((int64_t)chdir(AS(0))); }
static void imp_utimes(SeCpu *c)  { RET((int64_t)utimes(AS(0), (const struct timeval *)AP(1))); }
static void imp_opendir(SeCpu *c) { RET((uint64_t)(uintptr_t)opendir(AS(0))); }
static void imp_closedir(SeCpu *c){ RET((int64_t)closedir((DIR *)AP(0))); }

typedef struct {
    uint64_t d_ino;
    int64_t  d_off;
    uint16_t d_reclen;
    uint8_t  d_type;
    char     d_name[256];
} glibc_dirent_t;

static __thread glibc_dirent_t t_dirent;
static void imp_readdir(SeCpu *c)
{
    struct dirent *d = readdir((DIR *)AP(0));
    if (!d) RET(0);
    memset(&t_dirent, 0, sizeof t_dirent);
    t_dirent.d_ino = (uint64_t)d->d_ino;
    t_dirent.d_off = (int64_t)d->d_off;
    t_dirent.d_reclen = (uint16_t)sizeof(t_dirent);
    t_dirent.d_type = d->d_type;
    strncpy(t_dirent.d_name, d->d_name, sizeof(t_dirent.d_name) - 1);
    RET((uint64_t)(uintptr_t)&t_dirent);
}

static void imp_fcntl(SeCpu *c)
{
    int fd = AI(0), cmd = AI(1);
    long arg = (long)AL(2);
    if (cmd == F_SETFL) arg = translate_open_flags((int)arg);
    RET((int64_t)fcntl(fd, cmd, arg));
}
static void imp_ioctl(SeCpu *c) { RET((int64_t)ioctl(AI(0), (unsigned long)A(1), AP(2))); }

/* ---- Time, env, misc ---- */
static void imp_gettimeofday(SeCpu *c) { RET((int64_t)gettimeofday((struct timeval *)AP(0), AP(1))); }
static void imp_time(SeCpu *c)         { RET((int64_t)time((time_t *)AP(0))); }
static void imp_clock(SeCpu *c)        { RET((int64_t)clock()); }
static void imp_gmtime(SeCpu *c)       { RET((uint64_t)(uintptr_t)gmtime((const time_t *)AP(0))); }
static void imp_gmtime_r(SeCpu *c)     { RET((uint64_t)(uintptr_t)gmtime_r((const time_t *)AP(0), (struct tm *)AP(1))); }
static void imp_localtime_r(SeCpu *c)  { RET((uint64_t)(uintptr_t)localtime_r((const time_t *)AP(0), (struct tm *)AP(1))); }
static void imp_difftime(SeCpu *c)     { RETD(difftime((time_t)AL(0), (time_t)AL(1))); }
static void imp_sleep(SeCpu *c)        { RET(sleep(AU(0))); }
static void imp_usleep(SeCpu *c)       { RET((int64_t)usleep(AU(0))); }
static void imp_pause(SeCpu *c)        { RET((int64_t)pause()); }
static void imp_getenv(SeCpu *c)
{
    const char *k = AS(0);
    if (k && !strcmp(k, "HOME") && ol_userdir[0]) RET((uint64_t)(uintptr_t)ol_userdir);
    RET((uint64_t)(uintptr_t)getenv(k));
}
static void imp_getpid(SeCpu *c)       { RET((int64_t)getpid()); }
static void imp_getlogin_r(SeCpu *c)
{
    char *buf = (char *)AP(0); size_t sz = (size_t)A(1);
    if (buf && sz > 0) { strncpy(buf, "player", sz - 1); buf[sz - 1] = 0; }
    RET(0);
}
static void imp_rand(SeCpu *c)         { RET((int64_t)rand()); }
static void imp_srand(SeCpu *c)        { srand(AU(0)); RETV(); }
static void imp_errno_location(SeCpu *c) { RET((uint64_t)(uintptr_t)&errno); }
static void imp_backtrace(SeCpu *c)    { RET(0); }
static void imp_abort(SeCpu *c)        { ol_fatal(c, "guest called abort()"); }
static void imp_exit(SeCpu *c)         { ol_log("[exit] guest exit(%d)", AI(0)); _exit(AI(0)); }
static void imp_assert_fail(SeCpu *c)  { ol_fatal(c, "guest assert failed: %s (%s:%u)", AS(0), AS(1), AU(2)); }
static void imp_stack_chk_fail(SeCpu *c){ ol_fatal(c, "guest __stack_chk_fail"); }

static void imp_sysconf(SeCpu *c)
{
    int name = AI(0);
    switch (name) {
    case 2:  RET(sysconf(_SC_CLK_TCK));
    case 30: RET(sysconf(_SC_PAGESIZE));
    case 83: RET(sysconf(_SC_NPROCESSORS_CONF));
    case 84: RET(sysconf(_SC_NPROCESSORS_ONLN));
    case 85: RET(sysconf(_SC_PHYS_PAGES));
    default: RET(sysconf(name));
    }
}

static void imp_syscall(SeCpu *c)
{
    long num = (long)AL(0);
    if (num == 186) { /* x86-64 SYS_gettid */
        RET((int64_t)syscall(SYS_gettid));
    }
    ol_log("[sys] unhandled x86-64 syscall(%ld)", num);
    errno = ENOSYS;
    RET(-1);
}

/* qsort with guest comparator */
static __thread uint64_t t_qsort_cmp;
static __thread SeCpu   *t_qsort_cpu;
static int qsort_trampoline(const void *a, const void *b)
{
    return (int)(int32_t)ol_call(t_qsort_cpu, t_qsort_cmp, 2,
                                 (uint64_t)(uintptr_t)a, (uint64_t)(uintptr_t)b);
}
static void imp_qsort(SeCpu *c)
{
    uint64_t prev_cmp = t_qsort_cmp;
    SeCpu   *prev_cpu = t_qsort_cpu;
    t_qsort_cmp = A(3);
    t_qsort_cpu = c;
    qsort(AP(0), (size_t)A(1), (size_t)A(2), qsort_trampoline);
    t_qsort_cmp = prev_cmp;
    t_qsort_cpu = prev_cpu;
    RETV();
}

static void imp_setjmp(SeCpu *c)  { RET(0); }
static void imp_longjmp(SeCpu *c) { ol_fatal(c, "guest longjmp called (val=%d)", AI(1)); }

/* ---- Pthreads & Semaphores (opaque host-pointer wrapping inside guest structs) ---- */
#define OL_MUTEX_MAGIC 0x4F4C4D58u
#define OL_COND_MAGIC  0x4F4C4356u
#define OL_SEM_MAGIC   0x4F4C534Du

typedef struct { uint32_t magic; uint32_t flags; pthread_mutex_t *m; } ol_mutex_wrap_t;
typedef struct { uint32_t magic; uint32_t flags; pthread_cond_t  *cv; } ol_cond_wrap_t;
typedef struct { uint32_t magic; uint32_t flags; sem_t           *s; } ol_sem_wrap_t;

static pthread_mutex_t g_sync_init_mu = PTHREAD_MUTEX_INITIALIZER;

static pthread_mutex_t *get_mutex(void *p)
{
    ol_mutex_wrap_t *w = (ol_mutex_wrap_t *)p;
    if (__atomic_load_n(&w->magic, __ATOMIC_ACQUIRE) == OL_MUTEX_MAGIC) return w->m;
    pthread_mutex_lock(&g_sync_init_mu);
    if (w->magic != OL_MUTEX_MAGIC) {
        /* Detect glibc static PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP (__kind at offset 16 == 1) */
        int kind = 0;
        memcpy(&kind, (const uint8_t *)p + 16, 4);
        pthread_mutex_t *m = calloc(1, sizeof *m);
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        if (kind == 1) pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(m, &attr);
        pthread_mutexattr_destroy(&attr);
        w->m = m;
        __atomic_store_n(&w->magic, OL_MUTEX_MAGIC, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_sync_init_mu);
    return w->m;
}

static pthread_cond_t *get_cond(void *p)
{
    ol_cond_wrap_t *w = (ol_cond_wrap_t *)p;
    if (__atomic_load_n(&w->magic, __ATOMIC_ACQUIRE) == OL_COND_MAGIC) return w->cv;
    pthread_mutex_lock(&g_sync_init_mu);
    if (w->magic != OL_COND_MAGIC) {
        pthread_cond_t *cv = calloc(1, sizeof *cv);
        pthread_cond_init(cv, NULL);
        w->cv = cv;
        __atomic_store_n(&w->magic, OL_COND_MAGIC, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_sync_init_mu);
    return w->cv;
}

static sem_t *get_sem(void *p)
{
    ol_sem_wrap_t *w = (ol_sem_wrap_t *)p;
    if (__atomic_load_n(&w->magic, __ATOMIC_ACQUIRE) == OL_SEM_MAGIC) return w->s;
    return NULL;
}

static void imp_pthread_mutexattr_init(SeCpu *c)    { if (AP(0)) *(int *)AP(0) = 0; RET(0); }
static void imp_pthread_mutexattr_destroy(SeCpu *c) { RET(0); }
static void imp_pthread_mutexattr_settype(SeCpu *c) { if (AP(0)) *(int *)AP(0) = AI(1); RET(0); }
static void imp_pthread_mutex_init(SeCpu *c)
{
    ol_mutex_wrap_t *w = (ol_mutex_wrap_t *)AP(0);
    int gtype = AP(1) ? *(int *)AP(1) : 0;
    pthread_mutex_t *m = calloc(1, sizeof *m);
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    if (gtype == 1) pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    else if (gtype == 2) pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    int r = pthread_mutex_init(m, &attr);
    pthread_mutexattr_destroy(&attr);
    w->m = m;
    __atomic_store_n(&w->magic, OL_MUTEX_MAGIC, __ATOMIC_RELEASE);
    RET(r);
}
static void imp_pthread_mutex_destroy(SeCpu *c)
{
    ol_mutex_wrap_t *w = (ol_mutex_wrap_t *)AP(0);
    if (w && w->magic == OL_MUTEX_MAGIC) {
        pthread_mutex_destroy(w->m);
        free(w->m);
        w->magic = 0; w->m = NULL;
    }
    RET(0);
}
static void imp_pthread_mutex_lock(SeCpu *c)    { RET(pthread_mutex_lock(get_mutex(AP(0)))); }
static void imp_pthread_mutex_trylock(SeCpu *c) { RET(pthread_mutex_trylock(get_mutex(AP(0)))); }
static void imp_pthread_mutex_unlock(SeCpu *c)  { RET(pthread_mutex_unlock(get_mutex(AP(0)))); }
static void imp_pthread_mutex_timedlock(SeCpu *c)
{
#ifdef __ANDROID__
    pthread_mutex_t *m = get_mutex(AP(0));
    const struct timespec *ts = (const struct timespec *)AP(1);
    for (;;) {
        if (pthread_mutex_trylock(m) == 0) RET(0);
        struct timespec now;
        clock_gettime(CLOCK_REALTIME, &now);
        if (!ts || now.tv_sec > ts->tv_sec || (now.tv_sec == ts->tv_sec && now.tv_nsec >= ts->tv_nsec)) RET(ETIMEDOUT);
        usleep(500);
    }
#else
    RET(pthread_mutex_timedlock(get_mutex(AP(0)), (const struct timespec *)AP(1)));
#endif
}

static void imp_pthread_condattr_init(SeCpu *c)    { RET(0); }
static void imp_pthread_condattr_destroy(SeCpu *c) { RET(0); }
static void imp_pthread_cond_init(SeCpu *c)
{
    ol_cond_wrap_t *w = (ol_cond_wrap_t *)AP(0);
    pthread_cond_t *cv = calloc(1, sizeof *cv);
    int r = pthread_cond_init(cv, NULL);
    w->cv = cv;
    __atomic_store_n(&w->magic, OL_COND_MAGIC, __ATOMIC_RELEASE);
    RET(r);
}
static void imp_pthread_cond_destroy(SeCpu *c)
{
    ol_cond_wrap_t *w = (ol_cond_wrap_t *)AP(0);
    if (w && w->magic == OL_COND_MAGIC) {
        pthread_cond_destroy(w->cv);
        free(w->cv);
        w->magic = 0; w->cv = NULL;
    }
    RET(0);
}
static void imp_pthread_cond_signal(SeCpu *c)    { RET(pthread_cond_signal(get_cond(AP(0)))); }
static void imp_pthread_cond_broadcast(SeCpu *c) { RET(pthread_cond_broadcast(get_cond(AP(0)))); }
static void imp_pthread_cond_wait(SeCpu *c)      { RET(pthread_cond_wait(get_cond(AP(0)), get_mutex(AP(1)))); }
static void imp_pthread_cond_timedwait(SeCpu *c) { RET(pthread_cond_timedwait(get_cond(AP(0)), get_mutex(AP(1)), (const struct timespec *)AP(2))); }

static void imp_sem_init(SeCpu *c)
{
    ol_sem_wrap_t *w = (ol_sem_wrap_t *)AP(0);
    sem_t *s = calloc(1, sizeof *s);
    int r = sem_init(s, AI(1), AU(2));
    w->s = s;
    __atomic_store_n(&w->magic, OL_SEM_MAGIC, __ATOMIC_RELEASE);
    RET(r);
}
static void imp_sem_destroy(SeCpu *c)
{
    ol_sem_wrap_t *w = (ol_sem_wrap_t *)AP(0);
    if (w && w->magic == OL_SEM_MAGIC) {
        sem_destroy(w->s); free(w->s); w->magic = 0; w->s = NULL;
    }
    RET(0);
}
static void imp_sem_wait(SeCpu *c)      { sem_t *s = get_sem(AP(0)); RET(s ? sem_wait(s) : -1); }
static void imp_sem_trywait(SeCpu *c)   { sem_t *s = get_sem(AP(0)); RET(s ? sem_trywait(s) : -1); }
static void imp_sem_timedwait(SeCpu *c) { sem_t *s = get_sem(AP(0)); RET(s ? sem_timedwait(s, (const struct timespec *)AP(1)) : -1); }
static void imp_sem_post(SeCpu *c)      { sem_t *s = get_sem(AP(0)); RET(s ? sem_post(s) : -1); }

/* Guest thread creation */
typedef struct { uint64_t fn, arg; } thread_start_t;
static void *guest_thread_entry(void *vp)
{
    thread_start_t ts = *(thread_start_t *)vp;
    free(vp);
    SeCpu *c = calloc(1, sizeof *c);
    ol_thread_attach(c);
    uint64_t rv = ol_call(c, ts.fn, 1, ts.arg);
    ol_thread_detach();
    free(c);
    return (void *)(uintptr_t)rv;
}

typedef struct { int detachstate; size_t stacksize; int sched_prio; } ol_pattr_t;
static void imp_pthread_attr_init(SeCpu *c) { if (AP(0)) memset(AP(0), 0, sizeof(ol_pattr_t)); RET(0); }
static void imp_pthread_attr_destroy(SeCpu *c) { RET(0); }
static void imp_pthread_attr_setdetachstate(SeCpu *c) { if (AP(0)) ((ol_pattr_t *)AP(0))->detachstate = AI(1); RET(0); }
static void imp_pthread_attr_setstacksize(SeCpu *c)   { if (AP(0)) ((ol_pattr_t *)AP(0))->stacksize = (size_t)A(1); RET(0); }
static void imp_pthread_attr_setschedpolicy(SeCpu *c) { RET(0); }
static void imp_pthread_attr_getschedparam(SeCpu *c)  { if (AP(1)) *(int *)AP(1) = 0; RET(0); }
static void imp_pthread_attr_setschedparam(SeCpu *c)  { RET(0); }

static void imp_pthread_create(SeCpu *c)
{
    pthread_t *tid_out = (pthread_t *)AP(0);
    ol_pattr_t *ga = (ol_pattr_t *)AP(1);
    thread_start_t *ts = malloc(sizeof *ts);
    ts->fn = A(2);
    ts->arg = A(3);
    pthread_attr_t ha;
    pthread_attr_init(&ha);
    pthread_attr_setstacksize(&ha, 4u << 20); /* 4 MB host stack for JIT compilation */
    if (ga && ga->detachstate == 1) pthread_attr_setdetachstate(&ha, PTHREAD_CREATE_DETACHED);
    pthread_t th = 0;
    int r = pthread_create(&th, &ha, guest_thread_entry, ts);
    pthread_attr_destroy(&ha);
    if (r == 0 && tid_out) *tid_out = th;
    if (r != 0) free(ts);
    RET(r);
}
static void imp_pthread_join(SeCpu *c)         { RET(pthread_join((pthread_t)A(0), (void **)AP(1))); }
static void imp_pthread_detach(SeCpu *c)       { RET(pthread_detach((pthread_t)A(0))); }
static void imp_pthread_self(SeCpu *c)         { RET((uint64_t)pthread_self()); }
static void imp_pthread_exit(SeCpu *c)         { ol_thread_detach(); pthread_exit(AP(0)); }
static void imp_pthread_cancel(SeCpu *c)       { RET(0); }
static void imp_pthread_tryjoin_np(SeCpu *c)   { RET(EBUSY); }
static void imp_pthread_timedjoin_np(SeCpu *c) { RET(pthread_join((pthread_t)A(0), (void **)AP(1))); }
static void imp_pthread_setaffinity_np(SeCpu *c){ RET(0); }
static void imp_pthread_setname_np(SeCpu *c)   { RET(0); }
static void imp_pthread_getschedparam(SeCpu *c){ if (AP(1)) *(int *)AP(1) = 0; if (AP(2)) *(int *)AP(2) = 0; RET(0); }
static void imp_pthread_setschedparam(SeCpu *c){ RET(0); }
static void imp_pthread_yield(SeCpu *c)        { RET(sched_yield()); }
static void imp_sched_yield(SeCpu *c)          { RET(sched_yield()); }
static void imp_sched_get_priority_max(SeCpu *c){ RET(sched_get_priority_max(AI(0))); }
static void imp_sched_get_priority_min(SeCpu *c){ RET(sched_get_priority_min(AI(0))); }

/* pthread_key_* */
static void imp_pthread_key_create(SeCpu *c)
{
    pthread_key_t k = 0;
    int r = pthread_key_create(&k, NULL);
    if (r == 0 && AP(0)) *(uint32_t *)AP(0) = (uint32_t)k;
    RET(r);
}
static void imp_pthread_key_delete(SeCpu *c)  { RET(pthread_key_delete((pthread_key_t)AU(0))); }
static void imp_pthread_getspecific(SeCpu *c) { RET((uint64_t)(uintptr_t)pthread_getspecific((pthread_key_t)AU(0))); }
static void imp_pthread_setspecific(SeCpu *c) { RET(pthread_setspecific((pthread_key_t)AU(0), AP(1))); }

/* ---- Sockets (offline-safe passthrough) ---- */
static void imp_socket(SeCpu *c)      { RET((int64_t)socket(AI(0), AI(1), AI(2))); }
static void imp_bind(SeCpu *c)        { RET((int64_t)bind(AI(0), (const struct sockaddr *)AP(1), (socklen_t)AU(2))); }
static void imp_listen(SeCpu *c)      { RET((int64_t)listen(AI(0), AI(1))); }
static void imp_accept(SeCpu *c)      { RET((int64_t)accept(AI(0), (struct sockaddr *)AP(1), (socklen_t *)AP(2))); }
static void imp_connect(SeCpu *c)     { RET((int64_t)connect(AI(0), (const struct sockaddr *)AP(1), (socklen_t)AU(2))); }
static void imp_send(SeCpu *c)        { RET((int64_t)send(AI(0), AP(1), (size_t)A(2), AI(3))); }
static void imp_sendto(SeCpu *c)      { RET((int64_t)sendto(AI(0), AP(1), (size_t)A(2), AI(3), (const struct sockaddr *)AP(4), (socklen_t)AU(5))); }
static void imp_recv(SeCpu *c)        { RET((int64_t)recv(AI(0), AP(1), (size_t)A(2), AI(3))); }
static void imp_recvfrom(SeCpu *c)    { RET((int64_t)recvfrom(AI(0), AP(1), (size_t)A(2), AI(3), (struct sockaddr *)AP(4), (socklen_t *)AP(5))); }
static void imp_shutdown(SeCpu *c)    { RET((int64_t)shutdown(AI(0), AI(1))); }
static void imp_select(SeCpu *c)      { RET((int64_t)select(AI(0), (fd_set *)AP(1), (fd_set *)AP(2), (fd_set *)AP(3), (struct timeval *)AP(4))); }
static void imp_getsockname(SeCpu *c) { RET((int64_t)getsockname(AI(0), (struct sockaddr *)AP(1), (socklen_t *)AP(2))); }
static void imp_getsockopt(SeCpu *c)  { RET((int64_t)getsockopt(AI(0), AI(1), AI(2), AP(3), (socklen_t *)AP(4))); }
static void imp_setsockopt(SeCpu *c)  { RET((int64_t)setsockopt(AI(0), AI(1), AI(2), AP(3), (socklen_t)AU(4))); }
static void imp_gethostname(SeCpu *c) { RET((int64_t)gethostname((char *)AP(0), (size_t)A(1))); }
static void imp_inet_addr(SeCpu *c)   { RET((uint64_t)inet_addr(AS(0))); }
static void imp_gethostbyname(SeCpu *c){ RET((uint64_t)(uintptr_t)gethostbyname(AS(0))); }
static void imp_gethostbyaddr(SeCpu *c){ RET((uint64_t)(uintptr_t)gethostbyaddr(AP(0), (socklen_t)AU(1), AI(2))); }
static void imp_getaddrinfo(SeCpu *c) { RET((int64_t)getaddrinfo(AS(0), AS(1), (const struct addrinfo *)AP(2), (struct addrinfo **)AP(3))); }
static void imp_freeaddrinfo(SeCpu *c){ freeaddrinfo((struct addrinfo *)AP(0)); RETV(); }

/* ---- Zlib (direct native -lz; z_stream layout identical on LP64) ---- */
static void imp_compress(SeCpu *c)    { RET((int64_t)compress((Bytef *)AP(0), (uLongf *)AP(1), (const Bytef *)AP(2), (uLong)A(3))); }
static void imp_compress2(SeCpu *c)   { RET((int64_t)compress2((Bytef *)AP(0), (uLongf *)AP(1), (const Bytef *)AP(2), (uLong)A(3), AI(4))); }
static void imp_uncompress(SeCpu *c)  { RET((int64_t)uncompress((Bytef *)AP(0), (uLongf *)AP(1), (const Bytef *)AP(2), (uLong)A(3))); }
static void imp_crc32(SeCpu *c)       { RET((uint64_t)crc32((uLong)A(0), (const Bytef *)AP(1), AU(2))); }
static void imp_deflateInit2_(SeCpu *c){ RET((int64_t)deflateInit2_((z_streamp)AP(0), AI(1), AI(2), AI(3), AI(4), AI(5), AS(6), AI(7))); }
static void imp_deflate(SeCpu *c)     { RET((int64_t)deflate((z_streamp)AP(0), AI(1))); }
static void imp_deflateEnd(SeCpu *c)  { RET((int64_t)deflateEnd((z_streamp)AP(0))); }
static void imp_deflateReset(SeCpu *c){ RET((int64_t)deflateReset((z_streamp)AP(0))); }
static void imp_inflateInit_(SeCpu *c){ RET((int64_t)inflateInit_((z_streamp)AP(0), AS(1), AI(2))); }
static void imp_inflate(SeCpu *c)     { RET((int64_t)inflate((z_streamp)AP(0), AI(1))); }
static void imp_inflateEnd(SeCpu *c)  { RET((int64_t)inflateEnd((z_streamp)AP(0))); }
static void imp_inflateReset(SeCpu *c){ RET((int64_t)inflateReset((z_streamp)AP(0))); }

static const ol_export_t g_libc_exports[] = {
    {"__libc_start_main", imp_libc_start_main},
    {"__cxa_atexit", imp_cxa_atexit},
    {"__cxa_guard_acquire", imp_cxa_guard_acquire},
    {"__cxa_guard_release", imp_cxa_guard_release},
    {"__cxa_guard_abort", imp_cxa_guard_abort},
    {"__cxa_pure_virtual", imp_cxa_pure_virtual},
    {"__cxa_begin_catch", imp_cxa_begin_catch},
    {"__cxa_end_catch", imp_cxa_end_catch},
    {"__cxa_call_unexpected", imp_cxa_call_unexpected},
    {"_Unwind_Resume", imp_unwind_resume},
    {"__gxx_personality_v0", imp_gxx_personality},
    {"_Znwm", imp_new}, {"_Znam", imp_new}, {"_ZdlPv", imp_delete}, {"_ZdaPv", imp_delete},

    {"malloc", imp_malloc}, {"calloc", imp_calloc}, {"realloc", imp_realloc}, {"free", imp_free},
    {"memcpy", imp_memcpy}, {"__memcpy_chk", imp_memcpy_chk}, {"memmove", imp_memmove},
    {"memset", imp_memset}, {"memcmp", imp_memcmp},

    {"strlen", imp_strlen}, {"strcmp", imp_strcmp}, {"strncmp", imp_strncmp},
    {"strcasecmp", imp_strcasecmp}, {"strncasecmp", imp_strncasecmp},
    {"strcpy", imp_strcpy}, {"strncpy", imp_strncpy}, {"__strncpy_chk", imp_strncpy_chk},
    {"strcat", imp_strcat}, {"strncat", imp_strncat}, {"strchr", imp_strchr},
    {"strrchr", imp_strrchr}, {"strstr", imp_strstr}, {"strspn", imp_strspn},
    {"strcspn", imp_strcspn}, {"strdup", imp_strdup}, {"strerror", imp_strerror},
    {"strtol", imp_strtol}, {"strtoul", imp_strtoul}, {"strtoull", imp_strtoull}, {"strtod", imp_strtod},

    {"wcslen", imp_wcslen}, {"wcscmp", imp_wcscmp}, {"wcsncmp", imp_wcsncmp},
    {"wcscasecmp", imp_wcscasecmp}, {"wcscoll", imp_wcscoll}, {"wcscpy", imp_wcscpy},
    {"wcsncpy", imp_wcsncpy}, {"wcscat", imp_wcscat}, {"wcschr", imp_wcschr},
    {"wcsrchr", imp_wcsrchr}, {"wcsstr", imp_wcsstr}, {"wcstod", imp_wcstod},
    {"wcstoul", imp_wcstoul}, {"wcstoull", imp_wcstoull}, {"wcstombs", imp_wcstombs},

    {"isalpha", imp_isalpha}, {"isspace", imp_isspace}, {"isxdigit", imp_isxdigit},
    {"iswpunct", imp_iswpunct}, {"toupper", imp_toupper}, {"towupper", imp_towupper},
    {"setlocale", imp_setlocale}, {"localeconv", imp_localeconv},

    {"sin", imp_sin}, {"sinf", imp_sinf}, {"cos", imp_cos}, {"cosf", imp_cosf},
    {"tan", imp_tan}, {"tanf", imp_tanf}, {"asin", imp_asin}, {"asinf", imp_asinf},
    {"acos", imp_acos}, {"acosf", imp_acosf}, {"atan", imp_atan}, {"atanf", imp_atanf},
    {"atan2", imp_atan2}, {"atan2f", imp_atan2f}, {"exp", imp_exp}, {"expf", imp_expf},
    {"log", imp_log}, {"logf", imp_logf}, {"log10", imp_log10}, {"log10f", imp_log10f},
    {"pow", imp_pow}, {"powf", imp_powf}, {"sqrt", imp_sqrt}, {"sqrtf", imp_sqrtf},
    {"cbrtf", imp_cbrtf}, {"ceilf", imp_ceilf}, {"floor", imp_floor}, {"floorf", imp_floorf},
    {"roundf", imp_roundf}, {"fmod", imp_fmod}, {"frexp", imp_frexp}, {"ldexp", imp_ldexp},
    {"modf", imp_modf}, {"sincos", imp_sincos}, {"sincosf", imp_sincosf},
    {"__finitef", imp_finitef}, {"__isinff", imp_isinff}, {"__isnanf", imp_isnanf},

    {"printf", ol_imp_printf}, {"__printf_chk", ol_imp_printf_chk},
    {"fprintf", ol_imp_fprintf}, {"sprintf", ol_imp_sprintf}, {"snprintf", ol_imp_snprintf},
    {"vsprintf", ol_imp_vsprintf}, {"vsnprintf", ol_imp_vsnprintf}, {"vswprintf", ol_imp_vswprintf},
    {"__isoc99_sscanf", ol_imp_sscanf}, {"sscanf", ol_imp_sscanf}, {"swscanf", ol_imp_swscanf},

    {"__xstat", imp_xstat}, {"__fxstat", imp_fxstat},
    {"fopen", imp_fopen}, {"fclose", imp_fclose}, {"fread", imp_fread}, {"fwrite", imp_fwrite},
    {"fseek", imp_fseek}, {"ftell", imp_ftell}, {"fsetpos", imp_fsetpos}, {"fgets", imp_fgets},
    {"fputc", imp_fputc}, {"fflush", imp_fflush}, {"rewind", imp_rewind}, {"tmpfile", imp_tmpfile},
    {"puts", imp_puts}, {"open", imp_open}, {"__open_2", imp_open}, {"close", imp_close},
    {"read", imp_read}, {"write", imp_write}, {"lseek", imp_lseek}, {"lseek64", imp_lseek},
    {"access", imp_access}, {"unlink", imp_unlink}, {"rename", imp_rename}, {"mkdir", imp_mkdir},
    {"rmdir", imp_rmdir}, {"chdir", imp_chdir}, {"utimes", imp_utimes},
    {"opendir", imp_opendir}, {"readdir", imp_readdir}, {"closedir", imp_closedir},
    {"fcntl", imp_fcntl}, {"ioctl", imp_ioctl},

    {"gettimeofday", imp_gettimeofday}, {"time", imp_time}, {"clock", imp_clock},
    {"gmtime", imp_gmtime}, {"gmtime_r", imp_gmtime_r}, {"localtime_r", imp_localtime_r},
    {"difftime", imp_difftime}, {"sleep", imp_sleep}, {"usleep", imp_usleep}, {"pause", imp_pause},
    {"getenv", imp_getenv}, {"getpid", imp_getpid}, {"getlogin_r", imp_getlogin_r},
    {"rand", imp_rand}, {"srand", imp_srand}, {"__errno_location", imp_errno_location},
    {"backtrace", imp_backtrace}, {"abort", imp_abort}, {"exit", imp_exit},
    {"__assert_fail", imp_assert_fail}, {"__stack_chk_fail", imp_stack_chk_fail},
    {"sysconf", imp_sysconf}, {"syscall", imp_syscall}, {"qsort", imp_qsort},
    {"_setjmp", imp_setjmp}, {"longjmp", imp_longjmp},

    {"pthread_attr_init", imp_pthread_attr_init}, {"pthread_attr_destroy", imp_pthread_attr_destroy},
    {"pthread_attr_setdetachstate", imp_pthread_attr_setdetachstate},
    {"pthread_attr_setstacksize", imp_pthread_attr_setstacksize},
    {"pthread_attr_setschedpolicy", imp_pthread_attr_setschedpolicy},
    {"pthread_attr_getschedparam", imp_pthread_attr_getschedparam},
    {"pthread_attr_setschedparam", imp_pthread_attr_setschedparam},
    {"pthread_create", imp_pthread_create}, {"pthread_join", imp_pthread_join},
    {"pthread_detach", imp_pthread_detach}, {"pthread_self", imp_pthread_self},
    {"pthread_exit", imp_pthread_exit}, {"pthread_cancel", imp_pthread_cancel},
    {"pthread_tryjoin_np", imp_pthread_tryjoin_np}, {"pthread_timedjoin_np", imp_pthread_timedjoin_np},
    {"pthread_setaffinity_np", imp_pthread_setaffinity_np}, {"pthread_setname_np", imp_pthread_setname_np},
    {"pthread_getschedparam", imp_pthread_getschedparam}, {"pthread_setschedparam", imp_pthread_setschedparam},
    {"pthread_yield", imp_pthread_yield}, {"sched_yield", imp_sched_yield},
    {"sched_get_priority_max", imp_sched_get_priority_max}, {"sched_get_priority_min", imp_sched_get_priority_min},
    {"pthread_key_create", imp_pthread_key_create}, {"pthread_key_delete", imp_pthread_key_delete},
    {"pthread_getspecific", imp_pthread_getspecific}, {"pthread_setspecific", imp_pthread_setspecific},
    {"pthread_mutexattr_init", imp_pthread_mutexattr_init}, {"pthread_mutexattr_destroy", imp_pthread_mutexattr_destroy},
    {"pthread_mutexattr_settype", imp_pthread_mutexattr_settype},
    {"pthread_mutex_init", imp_pthread_mutex_init}, {"pthread_mutex_destroy", imp_pthread_mutex_destroy},
    {"pthread_mutex_lock", imp_pthread_mutex_lock}, {"pthread_mutex_trylock", imp_pthread_mutex_trylock},
    {"pthread_mutex_unlock", imp_pthread_mutex_unlock}, {"pthread_mutex_timedlock", imp_pthread_mutex_timedlock},
    {"pthread_condattr_init", imp_pthread_condattr_init}, {"pthread_condattr_destroy", imp_pthread_condattr_destroy},
    {"pthread_cond_init", imp_pthread_cond_init}, {"pthread_cond_destroy", imp_pthread_cond_destroy},
    {"pthread_cond_signal", imp_pthread_cond_signal}, {"pthread_cond_broadcast", imp_pthread_cond_broadcast},
    {"pthread_cond_wait", imp_pthread_cond_wait}, {"pthread_cond_timedwait", imp_pthread_cond_timedwait},
    {"sem_init", imp_sem_init}, {"sem_destroy", imp_sem_destroy}, {"sem_wait", imp_sem_wait},
    {"sem_trywait", imp_sem_trywait}, {"sem_timedwait", imp_sem_timedwait}, {"sem_post", imp_sem_post},

    {"socket", imp_socket}, {"bind", imp_bind}, {"listen", imp_listen}, {"accept", imp_accept},
    {"connect", imp_connect}, {"send", imp_send}, {"sendto", imp_sendto}, {"recv", imp_recv},
    {"recvfrom", imp_recvfrom}, {"shutdown", imp_shutdown}, {"select", imp_select},
    {"getsockname", imp_getsockname}, {"getsockopt", imp_getsockopt}, {"setsockopt", imp_setsockopt},
    {"gethostname", imp_gethostname}, {"inet_addr", imp_inet_addr},
    {"gethostbyname", imp_gethostbyname}, {"gethostbyaddr", imp_gethostbyaddr},
    {"getaddrinfo", imp_getaddrinfo}, {"freeaddrinfo", imp_freeaddrinfo},

    {"compress", imp_compress}, {"compress2", imp_compress2}, {"uncompress", imp_uncompress},
    {"crc32", imp_crc32}, {"deflateInit2_", imp_deflateInit2_}, {"deflate", imp_deflate},
    {"deflateEnd", imp_deflateEnd}, {"deflateReset", imp_deflateReset},
    {"inflateInit_", imp_inflateInit_}, {"inflate", imp_inflate},
    {"inflateEnd", imp_inflateEnd}, {"inflateReset", imp_inflateReset},
    {NULL, NULL}
};

void ol_register_libc(void)
{
    ol_register(g_libc_exports);
}
