/*
 * fs_trace.c - libc-level path bridge + failure tracing for the HAP process.
 *
 * WHY THIS EXISTS
 * ---------------
 * HAPs address their sandbox the OpenHarmony way:
 *     /data/storage/el2/base/files/...
 *     /data/storage/el1/bundle/...
 * Android has no /data/storage at all.  Every open/mkdir/stat on those paths
 * fails with ENOENT, and ArkUI-X built-in @ohos.file.fs swallows the errno, so
 * the HAP only ever saw strerror(0) == "Success":
 *   AMCL        cannot check JDK recovery state: Success
 *               cannot create directory runtime-fonts: Success
 *   cmclauncher failed to write received data to disk
 * Proved with the tracing build:
 *   open FAIL(2) /data/storage/el2/base/files/.amcl_input_host_descriptor_*.lock
 *   mkdir FAIL(2) /data/storage/el2/base/files/MG
 *
 * HOW IT IS FIXED
 * ---------------
 * libb.so is loaded first, so these same-named wrappers are what the engine
 * binds to.  Each one rewrites an OHOS sandbox prefix onto the real HAP module
 * directory (published in HOA_HAP_ROOT by HoaApplication) and then calls the
 * real bionic function.  Everything else is an untouched pass-through, and a
 * failure is logged with its real path and errno.
 */

#define _GNU_SOURCE
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <android/log.h>

#define FSTAG "HOA-FS"
#define FSLOG(...) __android_log_print(ANDROID_LOG_ERROR, FSTAG, __VA_ARGS__)
#define MAPBUF 1024

static int (*real_open)(const char *, int, ...);
static int (*real_openat)(int, const char *, int, ...);
static int (*real_mkdir)(const char *, mode_t);
static int (*real_mkdirat)(int, const char *, mode_t);
static int (*real_access)(const char *, int);
static int (*real_faccessat)(int, const char *, int, int);
static int (*real_stat)(const char *, struct stat *);
static int (*real_lstat)(const char *, struct stat *);
static ssize_t (*real_write)(int, const void *, size_t);
static int (*real_unlink)(const char *);

static const char *g_root;

__attribute__((constructor))
static void fs_trace_init(void)
{
    real_open      = (int (*)(const char *, int, ...))dlsym(RTLD_NEXT, "open");
    real_openat    = (int (*)(int, const char *, int, ...))dlsym(RTLD_NEXT, "openat");
    real_mkdir     = (int (*)(const char *, mode_t))dlsym(RTLD_NEXT, "mkdir");
    real_mkdirat   = (int (*)(int, const char *, mode_t))dlsym(RTLD_NEXT, "mkdirat");
    real_access    = (int (*)(const char *, int))dlsym(RTLD_NEXT, "access");
    real_faccessat = (int (*)(int, const char *, int, int))dlsym(RTLD_NEXT, "faccessat");
    real_stat      = (int (*)(const char *, struct stat *))dlsym(RTLD_NEXT, "stat");
    real_lstat     = (int (*)(const char *, struct stat *))dlsym(RTLD_NEXT, "lstat");
    real_write     = (ssize_t (*)(int, const void *, size_t))dlsym(RTLD_NEXT, "write");
    real_unlink    = (int (*)(const char *))dlsym(RTLD_NEXT, "unlink");
    FSLOG("fs_trace ready: open=%p mkdir=%p stat=%p write=%p",
          (void *)real_open, (void *)real_mkdir, (void *)real_stat, (void *)real_write);
}

static const char *hap_root(void)
{
    if (!g_root) {
        const char *r = getenv("HOA_HAP_ROOT");
        if (r && *r) {
            g_root = r;
            FSLOG("OHOS sandbox mapped to %s", r);
        }
    }
    return g_root;
}

/*
 * Rewrite an OpenHarmony sandbox path onto the HAP module directory.
 * Returns `path` unchanged when no rewrite applies.
 *
 *   /data/storage/el2/base/files/x   -> <root>/files/x
 *   /data/storage/el2/base/cache/x   -> <root>/cache/x
 *   /data/storage/el1/bundle/...     -> <root>/...
 */
static const char *map_path(const char *path, char *buf, size_t bufsz)
{
    static const char EL2[] = "/data/storage/el2/base";
    static const char EL1[] = "/data/storage/el1/bundle";
    const char *root;
    const char *suffix = NULL;

    if (!path || path[0] != '/') return path;

    if (strncmp(path, EL2, sizeof(EL2) - 1) == 0) {
        suffix = path + (sizeof(EL2) - 1);
    } else if (strncmp(path, EL1, sizeof(EL1) - 1) == 0) {
        suffix = path + (sizeof(EL1) - 1);
    } else {
        return path;
    }

    root = hap_root();
    if (!root || !*root) return path;

    if (snprintf(buf, bufsz, "%s%s", root, suffix) >= (int)bufsz) return path;
    return buf;
}

static int needs_mode(int flags)
{
    return (flags & O_CREAT) != 0 || (flags & O_TMPFILE) == O_TMPFILE;
}

int open(const char *path, int flags, ...)
{
    char buf[MAPBUF];
    mode_t mode = 0;
    if (needs_mode(flags)) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    const char *p = map_path(path, buf, sizeof(buf));
    int fd = real_open ? real_open(p, flags, mode) : -1;
    if (fd < 0) FSLOG("open FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return fd;
}

int openat(int dirfd, const char *path, int flags, ...)
{
    char buf[MAPBUF];
    mode_t mode = 0;
    if (needs_mode(flags)) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    const char *p = map_path(path, buf, sizeof(buf));
    int fd = real_openat ? real_openat(dirfd, p, flags, mode) : -1;
    if (fd < 0) FSLOG("openat FAIL(%d) dirfd=%d %s -> %s", errno, dirfd, path ? path : "(null)", p);
    return fd;
}

int mkdir(const char *path, mode_t mode)
{
    char buf[MAPBUF];
    const char *p = map_path(path, buf, sizeof(buf));
    int r = real_mkdir ? real_mkdir(p, mode) : -1;
    if (r != 0) FSLOG("mkdir FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return r;
}

int mkdirat(int dirfd, const char *path, mode_t mode)
{
    char buf[MAPBUF];
    const char *p = map_path(path, buf, sizeof(buf));
    int r = real_mkdirat ? real_mkdirat(dirfd, p, mode) : -1;
    if (r != 0) FSLOG("mkdirat FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return r;
}

int access(const char *path, int mode)
{
    char buf[MAPBUF];
    const char *p = map_path(path, buf, sizeof(buf));
    int r = real_access ? real_access(p, mode) : -1;
    if (r != 0 && strstr(p, "/libs/") == NULL)
        FSLOG("access FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return r;
}

int faccessat(int dirfd, const char *path, int mode, int flags)
{
    char buf[MAPBUF];
    const char *p = map_path(path, buf, sizeof(buf));
    int r = real_faccessat ? real_faccessat(dirfd, p, mode, flags) : -1;
    if (r != 0) FSLOG("faccessat FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return r;
}

int stat(const char *path, struct stat *bufout)
{
    char buf[MAPBUF];
    const char *p = map_path(path, buf, sizeof(buf));
    int r = real_stat ? real_stat(p, bufout) : -1;
    if (r != 0) FSLOG("stat FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return r;
}

int lstat(const char *path, struct stat *bufout)
{
    char buf[MAPBUF];
    const char *p = map_path(path, buf, sizeof(buf));
    int r = real_lstat ? real_lstat(p, bufout) : -1;
    if (r != 0) FSLOG("lstat FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return r;
}

ssize_t write(int fd, const void *buf, size_t count)
{
    ssize_t r = real_write ? real_write(fd, buf, count) : -1;
    if (r < 0) FSLOG("write FAIL(%d) fd=%d count=%zu", errno, fd, count);
    return r;
}

int unlink(const char *path)
{
    char buf[MAPBUF];
    const char *p = map_path(path, buf, sizeof(buf));
    int r = real_unlink ? real_unlink(p) : -1;
    if (r != 0) FSLOG("unlink FAIL(%d) %s -> %s", errno, path ? path : "(null)", p);
    return r;
}
