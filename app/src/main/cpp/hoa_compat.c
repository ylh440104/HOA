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

/*
 * Deliberately no <stdlib.h> here: bionic declares atexit() in a way that
 * turns our definition into a hidden local wrapper (LOCAL HIDDEN atexit +
 * __atexit_handler_wrapper), so the symbol never reaches .dynsym and HAP
 * libraries keep failing with "cannot locate symbol atexit".
 */

/*
 * NOTE: atexit is NOT defined here on purpose.
 *
 * bionic's <stdlib.h> expands atexit() into a hidden local wrapper, and an
 * assembly alias collides with that wrapper (ld: duplicate symbol atexit).
 * The real fix lives in the musl bridge: CI rebuilds libb.so from musl
 * sources, and musl_stubs.c + libb.map export atexit/__fd_chk from there.
 * libb is in every HAP .so's DT_NEEDED closure, so those symbols resolve.
 */

__attribute__((weak)) int __fd_chk(int fd)
{
    return fd;
}

/* ---------------------------------------------------------------------------
 * libpasteboard (API 20 API surface)
 *
 * The prebuilt libpasteboard.so shipped in the official APK only exports the
 * older pasteboard API.  libentry.so imports these newer entry points, so
 * dlopen() failed with:
 *   cannot locate symbol "OH_Pasteboard_Create" referenced by libentry.so
 * The symbols are provided here (weak) so they resolve globally.
 * Create returns NULL, i.e. "clipboard unavailable", which callers handle.
 * ------------------------------------------------------------------------- */

__attribute__((weak)) void *OH_Pasteboard_Create(void)
{
    return 0;
}

__attribute__((weak)) void OH_Pasteboard_Destroy(void *pasteboard)
{
    (void)pasteboard;
}

__attribute__((weak)) int OH_Pasteboard_SetData(void *pasteboard, void *data)
{
    (void)pasteboard; (void)data;
    return -1;
}

__attribute__((weak)) int OH_Pasteboard_GetData(void *pasteboard, void **data)
{
    (void)pasteboard;
    if (data) *data = 0;
    return -1;
}

__attribute__((weak)) int OH_Pasteboard_HasType(void *pasteboard, const char *type)
{
    (void)pasteboard; (void)type;
    return 0;
}

/*
 * Proxy environment injection.
 *
 * ArkUI-X's @ohos.net.http (libcurl) cannot resolve hostnames on Android:
 * every request fails with
 *   [DnsFail] Could not resolve hostname
 * even though the platform resolver works (the device runs a Clash-style
 * proxy with fake-ip DNS at 127.0.0.1:7890).  libcurl on this build does its
 * own resolution and never asks bionic, so it has no usable nameserver.
 *
 * libcurl does honour the standard proxy environment variables, and its HTTP
 * proxy path lets the proxy do the name resolution.  This JNI hook lets the
 * Java side (HoaApplication) publish http_proxy / https_proxy / all_proxy
 * before any HAP code runs.
 */
#include <jni.h>
#include <stdlib.h>
#include <string.h>

JNIEXPORT void JNICALL
Java_app_hackeris_hoa_NativeEnv_set(JNIEnv *env, jclass clazz, jstring key, jstring value)
{
    (void)clazz;
    if (key == NULL || value == NULL) return;

    const char *k = (*env)->GetStringUTFChars(env, key, NULL);
    const char *v = (*env)->GetStringUTFChars(env, value, NULL);
    if (k != NULL && v != NULL) {
        setenv(k, v, 1);
    }
    if (k != NULL) (*env)->ReleaseStringUTFChars(env, key, k);
    if (v != NULL) (*env)->ReleaseStringUTFChars(env, value, v);
}
