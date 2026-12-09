/*
 * libfileshare.so -- minimal @ohos.fileshare NAPI module.
 *
 * ArkUI-X ships systemres/abc/fileshare.abc, which needs the native module
 * "fileshare".  Without it the module exports undefined and AMCL's
 * EntryAbility dies during Evaluate with:
 *
 *   export objects of native so is undefined, so name is @ohos:fileshare
 *   TypeError: Cannot read property OperationMode of undefined
 *
 * This stub registers the module and exports the OperationMode enum
 * (READ_MODE / WRITE_MODE) that the HAP reads at module scope.
 *
 * NAPI entry points are resolved with dlsym() at load time, so this library
 * has no link-time dependency on libace_napi.z.so and works regardless of
 * which namespace the NAPI runtime lives in.
 */

#include <stdint.h>
#include <stddef.h>
#include <dlfcn.h>

typedef struct napi_env__ *napi_env;
typedef struct napi_value__ *napi_value;
typedef napi_value (*napi_addon_register_func)(napi_env env, napi_value exports);
typedef int napi_status;

typedef struct {
    int nm_version;
    unsigned int nm_flags;
    const char *nm_filename;
    napi_addon_register_func nm_register_func;
    const char *nm_modname;
    void *nm_priv;
    void *reserved[4];
} napi_module;

typedef napi_status (*fn_register)(napi_module *);
typedef napi_status (*fn_create_object)(napi_env, napi_value *);
typedef napi_status (*fn_create_int32)(napi_env, int32_t, napi_value *);
typedef napi_status (*fn_set_named_property)(napi_env, napi_value, const char *, napi_value);

static fn_create_object g_create_object = NULL;
static fn_create_int32 g_create_int32 = NULL;
static fn_set_named_property g_set_named_property = NULL;

static napi_value Init(napi_env env, napi_value exports)
{
    napi_value opMode = NULL;
    napi_value v = NULL;

    if (g_create_object == NULL || g_create_int32 == NULL || g_set_named_property == NULL) {
        return exports;
    }
    g_create_object(env, &opMode);
    if (opMode == NULL) {
        return exports;
    }
    g_create_int32(env, 0, &v);
    g_set_named_property(env, opMode, "READ_MODE", v);
    g_create_int32(env, 1, &v);
    g_set_named_property(env, opMode, "WRITE_MODE", v);
    g_set_named_property(env, exports, "OperationMode", opMode);
    return exports;
}

static napi_module g_fileshare_module = {
    1, 0, __FILE__, Init, "fileshare", NULL, {0, 0, 0, 0}
};

__attribute__((constructor)) static void fileshare_register(void)
{
    void *handle = dlopen("libace_napi.z.so", RTLD_NOW | RTLD_GLOBAL);
    if (handle == NULL) {
        handle = dlopen("libarkui_android.so", RTLD_NOW | RTLD_GLOBAL);
    }
    if (handle == NULL) {
        return;
    }
    fn_register reg = (fn_register)dlsym(handle, "napi_module_register");
    g_create_object = (fn_create_object)dlsym(handle, "napi_create_object");
    g_create_int32 = (fn_create_int32)dlsym(handle, "napi_create_int32");
    g_set_named_property = (fn_set_named_property)dlsym(handle, "napi_set_named_property");
    if (reg != NULL) {
        reg(&g_fileshare_module);
    }
}
