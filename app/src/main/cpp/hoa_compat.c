/*
 * libhoa_compat.so -- extra libc symbols that HOA's prebuilt libb.so does
 * not export.
 *
 * HapInstaller rewrites every HAP .so DT_NEEDED entry from "libc.so" to
 * "libb.so".  libb.so is a musl subset, so any libc function it does not
 * implement becomes an unresolvable symbol and dlopen() fails, e.g.
 *
 *   cannot locate symbol "atexit" referenced by libgl4es.so
 *   cannot locate symbol "__fd_chk" referenced by libcurl.so
 *
 * This library is loaded with System.loadLibrary() before any HAP .so, so
 * the symbols resolve globally.  The definitions are weak: when libb.so is
 * rebuilt from source (musl_stubs.c now provides the same symbols) the
 * strong definition wins and nothing changes.
 */

#include <stdlib.h>

#define HOA_ATEXIT_MAX 64

static void (*g_hoa_atexit_handlers[HOA_ATEXIT_MAX])(void);
static int g_hoa_atexit_count = 0;

__attribute__((weak)) int atexit(void (*function)(void))
{
    if (function == NULL) return -1;
    if (g_hoa_atexit_count >= HOA_ATEXIT_MAX) return -1;
    g_hoa_atexit_handlers[g_hoa_atexit_count++] = function;
    return 0;
}

__attribute__((weak)) int __fd_chk(int fd)
{
    return fd;
}
