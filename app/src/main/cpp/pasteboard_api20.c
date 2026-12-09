/*
 * libhoa_paste.so -- API 20 pasteboard entry points.
 *
 * libentry.so / libglfw.so / libamcl_sdl_controller.so import:
 *   OH_Pasteboard_Create / Destroy / SetData / GetData / HasType
 * but the prebuilt libpasteboard.so in the official APK only ships the
 * older NAPI module surface and does not export them, so dlopen() fails:
 *
 *   cannot locate symbol "OH_Pasteboard_Create" referenced by libentry.so
 *
 * HapInstaller rewrites their DT_NEEDED entry
 *   libpasteboard.so -> libhoa_paste.so   (same byte length, in-place patch)
 * so these symbols resolve from this library.  The real libpasteboard.so is
 * kept for the @ohos.pasteboard NAPI module.
 *
 * Create returns NULL == "clipboard unavailable"; callers degrade.
 */

#include <stddef.h>

void *OH_Pasteboard_Create(void)
{
    return NULL;
}

void OH_Pasteboard_Destroy(void *pasteboard)
{
    (void)pasteboard;
}

int OH_Pasteboard_SetData(void *pasteboard, void *data)
{
    (void)pasteboard; (void)data;
    return -1;
}

int OH_Pasteboard_GetData(void *pasteboard, void **data)
{
    (void)pasteboard;
    if (data) *data = NULL;
    return -1;
}

int OH_Pasteboard_HasType(void *pasteboard, const char *type)
{
    (void)pasteboard; (void)type;
    return 0;
}
