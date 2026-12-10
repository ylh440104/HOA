/*
 * fs_trace.c - libc-level file syscall tracing for the HAP process.
 *
 * Why: ArkUI-X's built-in @ohos.file.fs swallows the real errno, so every
 * failure surfaced as strerror(0) == "Success":
 *   AMCL:       cannot check JDK recovery state: Success
 *               cannot create directory runtime-fonts: Success
 *   cmclauncher: failed to write received data to disk
 * We cannot replace that module (it lives inside the prebuilt
 * libarkui_android.so), but libb.so is loaded first with global visibility, so
 * these same-named wrappers are the ones later libraries bind to.
 *
 * Every wrapper is a pure pass-through to bionic; it only logs.  Nothing here
 * changes behaviour, so it is safe to ship while we learn what actually fails.
 */

#define _GNU_SOURCE
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <android/log.h>

#define FSTAG "HOA-FS"
#define FSLOG(...) __android_log_print(ANDROID_LOG_ERROR, FSTAG, __VA_ARGS__)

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
static int (*real_rename)(const char *, const char *);

__attribute__((constructor))
static void fs_trace_init(void)
{
    real_open     = (int (*)(const char *, int, ...))dlsym(RTLD_NEXT, "open");
    real_openat   = (int (*)(int, const char *, int, ...))dlsym(RTLD_NEXT, "openat");
    real_mkdir    = (int (*)(const char *, mode_t))dlsym(RTLD_NEXT, "mkdir");
    real_mkdirat  = (int (*)(int, const char *, mode_t))dlsym(RTLD_NEXT, "mkdirat");
    real_access   = (int (*)(const char *, int))dlsym(RTLD_NEXT, "access");
    real_faccessat= (int (*)(int, const char *, int, int))dlsym(RTLD_NEXT, "faccessat");
    real_stat     = (int (*)(const char *, struct stat *))dlsym(RTLD_NEXT, "stat");
    real_lstat    = (int (*)(const char *, struct stat *))dlsym(RTLD_NEXT, "lstat");
    real_write    = (ssize_t (*)(int, const void *, size_t))dlsym(RTLD_NEXT, "write");
    real_unlink   = (int (*)(const char *))dlsym(RTLD_NEXT, "unlink");
    real_rename   = (int (*)(const char *, const char *))dlsym(RTLD_NEXT, "rename");
    FSLOG("fs_trace ready: open=%p mkdir=%p stat=%p write=%p",
          (void *)real_open, (void *)real_mkdir, (void *)real_stat, (void *)real_write);
}

static int needs_mode(int flags)
{
    int acc = flags & O_ACCMODE;
    return (acc == O_CREAT) || (flags & O_CREAT) || (flags & O_TMPFILE) == O_TMPFILE;
}

int open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (needs_mode(flags)) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    int fd = real_open ? real_open(path, flags, mode) : -1;
    if (fd < 0) FSLOG("open FAIL(%d) %s flags=0x%x", errno, path ? path : "(null)", flags);
    return fd;
}

int openat(int dirfd, const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (needs_mode(flags)) {
        va_list ap; va_start(ap, flags); mode = (mode_t)va_arg(ap, int); va_end(ap);
    }
    int fd = real_openat ? real_openat(dirfd, path, flags, mode) : -1;
    if (fd < 0) FSLOG("openat FAIL(%d) dirfd=%d %s flags=0x%x", errno, dirfd, path ? path : "(null)", flags);
    return fd;
}

int mkdir(const char *path, mode_t mode)
{
    int r = real_mkdir ? real_mkdir(path, mode) : -1;
    if (r != 0) FSLOG("mkdir FAIL(%d) %s", errno, path ? path : "(null)");
    return r;
}

int mkdirat(int dirfd, const char *path, mode_t mode)
{
    int r = real_mkdirat ? real_mkdirat(dirfd, path, mode) : -1;
    if (r != 0) FSLOG("mkdirat FAIL(%d) dirfd=%d %s", errno, dirfd, path ? path : "(null)");
    return r;
}

int access(const char *path, int mode)
{
    int r = real_access ? real_access(path, mode) : -1;
    if (r != 0) FSLOG("access FAIL(%d) %s mode=%d", errno, path ? path : "(null)", mode);
    return r;
}

int faccessat(int dirfd, const char *path, int mode, int flags)
{
    int r = real_faccessat ? real_faccessat(dirfd, path, mode, flags) : -1;
    if (r != 0) FSLOG("faccessat FAIL(%d) dirfd=%d %s", errno, dirfd, path ? path : "(null)");
    return r;
}

int stat(const char *path, struct stat *buf)
{
    int r = real_stat ? real_stat(path, buf) : -1;
    if (r != 0) FSLOG("stat FAIL(%d) %s", errno, path ? path : "(null)");
    return r;
}

int lstat(const char *path, struct stat *buf)
{
    int r = real_lstat ? real_lstat(path, buf) : -1;
    if (r != 0) FSLOG("lstat FAIL(%d) %s", errno, path ? path : "(null)");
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
    int r = real_unlink ? real_unlink(path) : -1;
    if (r != 0) FSLOG("unlink FAIL(%d) %s", errno, path ? path : "(null)");
    return r;
}

int rename(const char *oldpath, const char *newpath)
{
    int r = real_rename ? real_rename(oldpath, newpath) : -1;
    if (r != 0) FSLOG("rename FAIL(%d) %s -> %s", errno,
                      oldpath ? oldpath : "(null)", newpath ? newpath : "(null)");
    return r;
}
