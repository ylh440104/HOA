/*
 * musl_missing_syms.c - libc symbols that OHOS/musl-built HAP .so files
 * import but bionic does not provide.
 *
 * Every .so in a HAP has its DT_NEEDED "libc.so" rewritten to "libb.so"
 * by HOA's ELF patcher.  Any libc symbol referenced by those libraries
 * must therefore be exported by libb.so, otherwise dlopen() fails with:
 *   dlopen failed: cannot locate symbol "X" referenced by "..."
 *
 * Observed missing symbols when loading AMCL's native libraries:
 *   libamcl_lwjgl_jemalloc.so  -> issetugid
 *   libfontconfig.so           -> (transitively)
 *   libjnidispatch*.so         -> (transitively)
 */

#include <unistd.h>
#include <stdint.h>

/* issetugid: BSD/musl "is the process setuid/setgid?" primitive.
 * An Android app can never be setuid, so 0 is always correct. */
int issetugid(void)
{
    return 0;
}

/* secure_getenv: musl exposes it as a getenv alias when not setuid. */
extern char *getenv(const char *);

char *secure_getenv(const char *name)
{
    return getenv(name);
}
urn getenv(name);
}
