/*
 * OHOS NDK compatibility stubs for HOA.
 *
 * A HAP built with the HarmonyOS SDK links against a set of OHOS system
 * libraries (libnative_window.so, libudmf.so, libace_ndk.z.so, ...).  None of
 * them exist on Android, so the dynamic linker refuses to load any HAP .so
 * that has them in DT_NEEDED.
 *
 * This single source file is compiled once per SONAME (see app/CMakeLists.txt)
 * with a different STUB_* macro.  Every entry point is a fail-safe stub: it
 * never touches caller memory, returns 0 (or NULL) and therefore lets dlopen()
 * succeed so the HAP can get past native-library loading.
 */

#include <stdint.h>
#include <stddef.h>

#if defined(STUB_NATIVE_WINDOW)
/* libnative_window.so */
int OH_NativeWindow_NativeObjectReference(void *object) { (void)object; return 0; }
int OH_NativeWindow_NativeObjectUnreference(void *object) { (void)object; return 0; }
int OH_NativeWindow_NativeWindowHandleOpt(void *window, int code, ...) { (void)window; (void)code; return 0; }
int OH_NativeWindow_NativeWindowSetScalingModeV2(void *window, int mode) { (void)window; (void)mode; return 0; }

/* ConsumerSurface — referenced by libmobilegl.so (AMCL's GL backend).
 * These hand an OHOS producer surface to the renderer.  Android has no
 * OHOS buffer queue, so creation returns NULL and callers fall back to
 * their EGL path. */
void *OH_ConsumerSurface_Create(void) { return NULL; }
int OH_ConsumerSurface_Destroy(void *surface) { (void)surface; return -1; }
int OH_ConsumerSurface_SetDefaultUsage(void *surface, uint64_t usage) { (void)surface; (void)usage; return -1; }
int OH_ConsumerSurface_SetDefaultWidthAndHeight(void *surface, uint64_t width, uint64_t height) {
    (void)surface; (void)width; (void)height;
    return -1;
}
int OH_ConsumerSurface_AcquireBuffer(void *surface, void **buffer, int *fenceFd) {
    (void)surface;
    if (buffer) *buffer = NULL;
    if (fenceFd) *fenceFd = -1;
    return -1;
}
int OH_ConsumerSurface_ReleaseBuffer(void *surface, void *buffer) { (void)surface; (void)buffer; return -1; }
int OH_ConsumerSurface_IsSupported(void *surface) { (void)surface; return 0; }

#elif defined(STUB_NATIVE_IMAGE)
/* libnative_image.so */
void *OH_NativeImage_AcquireNativeWindow(void *image) { (void)image; return NULL; }
int OH_NativeImage_AcquireNativeWindowBuffer(void *image, void **buffer, void **releaseFence) {
    (void)image;
    if (buffer) *buffer = NULL;
    if (releaseFence) *releaseFence = NULL;
    return 0;
}
int OH_NativeImage_Destroy(void **image) { if (image) *image = NULL; return 0; }
int OH_NativeImage_ReleaseNativeWindowBuffer(void *image, void *buffer, int fenceFd) {
    (void)image; (void)buffer; (void)fenceFd;
    return 0;
}

#elif defined(STUB_UDMF)
/* libudmf.so */
void *OH_UdmfData_Create(void) { return NULL; }
void OH_UdmfData_Destroy(void *data) { (void)data; }
int OH_UdmfData_AddRecord(void *data, void *record) { (void)data; (void)record; return 0; }
int OH_UdmfData_GetRecords(void *data, void **records, unsigned int *count) {
    (void)data;
    if (records) *records = NULL;
    if (count) *count = 0;
    return 0;
}
void *OH_UdmfRecord_Create(void) { return NULL; }
void OH_UdmfRecord_Destroy(void *record) { (void)record; }
int OH_UdmfRecord_AddPlainText(void *record, const char *text) { (void)record; (void)text; return 0; }
int OH_UdmfRecord_GetPlainText(void *record, char **text) {
    (void)record;
    if (text) *text = NULL;
    return 0;
}

/* UTD plain-text descriptor (API 20) */
void *OH_UdsPlainText_Create(void) { return NULL; }
void OH_UdsPlainText_Destroy(void *uds) { (void)uds; }
int OH_UdsPlainText_SetContent(void *uds, const char *content)
{
    (void)uds; (void)content;
    return -1;
}
int OH_UdsPlainText_GetContent(void *uds, char **content)
{
    (void)uds;
    if (content) *content = NULL;
    return -1;
}

#elif defined(STUB_ACE_NDK)
/* libace_ndk.z.so (input-event helpers used by game/NDK code) */
float OH_ArkUI_AxisEvent_GetVerticalAxisValue(void *event) { (void)event; return 0.0f; }
int32_t OH_ArkUI_UIInputEvent_GetDeviceId(void *event) { (void)event; return 0; }
int64_t OH_ArkUI_UIInputEvent_GetEventTime(void *event) { (void)event; return 0; }
int32_t OH_ArkUI_UIInputEvent_GetToolType(void *event) { (void)event; return 0; }
/* XComponent input callbacks (API 20) */
int32_t OH_NativeXComponent_GetTouchEventSourceType(void *component, void *event, int32_t *sourceType)
{
    (void)component; (void)event;
    if (sourceType) *sourceType = 0;
    return 0;
}
int32_t OH_NativeXComponent_RegisterUIInputEventCallback(void *component, void *callback, void *data, int32_t type)
{
    (void)component; (void)callback; (void)data; (void)type;
    return -1;
}

#elif defined(STUB_HIDEBUG)
/* libohhidebug.so */
int OH_HiDebug_GetSystemMemInfo(void *memInfo) { (void)memInfo; return 0; }

#elif defined(STUB_DISPLAY_MANAGER)
/* libnative_display_manager.so */
void *OH_NativeDisplayManager_CreateDisplayById(uint64_t displayId) { (void)displayId; return NULL; }
int OH_NativeDisplayManager_DestroyDisplay(void *display) { (void)display; return 0; }
int OH_NativeDisplayManager_GetDefaultDisplayId(uint64_t *displayId) {
    if (displayId) *displayId = 0;
    return 0;
}
int OH_NativeDisplayManager_GetDefaultDisplayRefreshRate(uint32_t *refreshRate) {
    if (refreshRate) *refreshRate = 60;
    return 0;
}

#elif defined(STUB_VSYNC)
/* libnative_vsync.so */
void *OH_NativeVSync_Create(const char *name, unsigned int length) {
    (void)name; (void)length;
    return NULL;
}
void OH_NativeVSync_Destroy(void *vsync) { (void)vsync; }
int OH_NativeVSync_RequestFrame(void *vsync, void (*callback)(long long, void *), void *data) {
    (void)vsync; (void)callback; (void)data;
    return 0;
}
int OH_NativeVSync_SetExpectedFrameRateRange(void *vsync, void *range) { (void)vsync; (void)range; return 0; }

#elif defined(STUB_ABILITY_ACCESS)
/* libability_access_control.so -- report every permission as granted */
int OH_AT_CheckSelfPermission(const char *permission) { (void)permission; return 0; }

#elif defined(STUB_ABILITY_RUNTIME)
/* libability_runtime.so */
int OH_AbilityRuntime_ApplicationContextGetBundleName(char **bundleName) {
    if (bundleName) *bundleName = NULL;
    return -1;
}
int OH_AbilityRuntime_ApplicationContextGetFilesDir(char **filesDir) {
    if (filesDir) *filesDir = NULL;
    return -1;
}

#elif defined(STUB_BATTERY_INFO)
/* libohbattery_info.so */
int OH_BatteryInfo_GetCapacity(int32_t *capacity) {
    if (capacity) *capacity = 100;
    return 0;
}
int OH_BatteryInfo_GetPluggedType(int32_t *pluggedType) {
    if (pluggedType) *pluggedType = 0;
    return 0;
}

#elif defined(STUB_QOS)
/* libqos.so */
int OH_QoS_GetThreadQoS(int32_t *qos) { if (qos) *qos = 0; return 0; }
int OH_QoS_ResetThreadQoS(void) { return 0; }
int OH_QoS_SetThreadQoS(int32_t qos) { (void)qos; return 0; }

#else
#error "ohos_ndk_stubs.c: no STUB_* macro selected"
#endif
