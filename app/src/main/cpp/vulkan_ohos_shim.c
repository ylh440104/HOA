/*
 * libvulkan_ohos.so - Vulkan shim for OHOS-built HAP libraries.
 *
 * libmobilegl.so (AMCL's GL/Vulkan backend) imports the whole Vulkan 1.0
 * surface plus vkCreateSurfaceOHOS, an OHOS-only extension entry point.
 * Android's /system/lib64/libvulkan.so has everything except that one
 * symbol, so dlopen() of libmobilegl.so fails outright.
 *
 * This shim re-exports the Vulkan entry points that OHOS libraries look for
 * and maps vkCreateSurfaceOHOS onto the Android equivalent.
 */

#include <stdint.h>
#include <dlfcn.h>

/* VkResult / VkSurfaceKHR are 32/64-bit integers. */
typedef int32_t VkResult;
typedef uint64_t VkSurfaceKHR;
typedef uint64_t VkInstance;

/* OHOS NativeWindowHandle (the native window pointer). */
typedef void *OHNativeWindow;

static void *(*real_vkGetInstanceProcAddr)(VkInstance, const char *);

static void *load_vulkan(void)
{
    static void *h;
    if (!h) h = dlopen("libvulkan.so", RTLD_NOW | RTLD_GLOBAL);
    return h;
}

void *vkGetInstanceProcAddr(VkInstance instance, const char *name)
{
    if (!real_vkGetInstanceProcAddr) {
        void *h = load_vulkan();
        if (h) real_vkGetInstanceProcAddr =
            (void *(*)(VkInstance, const char *))dlsym(h, "vkGetInstanceProcAddr");
    }
    if (!real_vkGetInstanceProcAddr) return 0;
    return real_vkGetInstanceProcAddr(instance, name);
}

/*
 * vkCreateSurfaceOHOS(instance, const VkSurfaceCreateInfoOHOS *pCreateInfo,
 *                     const VkAllocationCallbacks *, VkSurfaceKHR *pSurface)
 *
 * VkSurfaceCreateInfoOHOS starts with { sType, pNext, flags, window }.
 * Android's equivalent is vkCreateAndroidSurfaceKHR with
 * VkAndroidSurfaceCreateInfoKHR { sType, pNext, flags, window } - identical
 * layout, so we can forward the window pointer straight through.
 */
typedef struct {
    int32_t  sType;
    const void *pNext;
    uint32_t flags;
    OHNativeWindow window;
} SurfaceCreateInfoOHOS;

typedef void *(*CreateAndroidSurfaceFn)(VkInstance, const void *, const void *, VkSurfaceKHR *);

VkResult vkCreateSurfaceOHOS(VkInstance instance,
                             const SurfaceCreateInfoOHOS *pCreateInfo,
                             const void *pAllocator,
                             VkSurfaceKHR *pSurface)
{
    CreateAndroidSurfaceFn fn = 0;
    void *h = load_vulkan();
    if (!h) return -9; /* VK_ERROR_INITIALIZATION_FAILED */
    fn = (CreateAndroidSurfaceFn)dlsym(h, "vkCreateAndroidSurfaceKHR");
    if (!fn) return -3; /* VK_ERROR_EXTENSION_NOT_PRESENT */
    return fn(instance, pCreateInfo, pAllocator, pSurface);
}
