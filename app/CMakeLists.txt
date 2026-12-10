cmake_minimum_required(VERSION 3.18.1)
project("hoa_native_stubs")

# libace_napi.z.so — OHOS NAPI stub
# Re-exports NAPI symbols from libarkui_android.so at runtime.
# SONAME must be "libace_napi.z.so" to match OHOS HAP DT_NEEDED.
add_library(ace_napi_z SHARED src/main/cpp/ace_napi_z_stub.c)

set_target_properties(ace_napi_z PROPERTIES
    OUTPUT_NAME "ace_napi.z"
    LINK_FLAGS "-Wl,-soname,libace_napi.z.so -nostartfiles -nostdlib"
)

# Link against libarkui_android.so to validate symbols at link time.
# At runtime, the dynamic linker resolves them transitively through the APK.
target_link_directories(ace_napi_z PRIVATE ${CMAKE_SOURCE_DIR}/src/main/jniLibs/${ANDROID_ABI})
target_link_libraries(ace_napi_z PRIVATE arkui_android)

# libhilog_ndk.z.so — OHOS hilog NDK stub
# Forwards OH_LOG_Print to Android's __android_log_print.
# SONAME must be "libhilog_ndk.z.so" to match OHOS HAP DT_NEEDED.
add_library(hilog_ndk_z SHARED src/main/cpp/hilog_stub.c)

set_target_properties(hilog_ndk_z PROPERTIES
    OUTPUT_NAME "hilog_ndk.z"
    LINK_FLAGS "-Wl,-soname,libhilog_ndk.z.so -nostartfiles"
)

target_link_libraries(hilog_ndk_z PRIVATE log)

# libohaudio.so — OHOS OHAudio stub
# Provides dummy OH_AudioStreamBuilder_* / OH_AudioRenderer_* symbols.
# GenerateRenderer returns AUDIOSTREAM_ERROR_SYSTEM so callers can
# fall back to silent / no-audio mode.
# SONAME must be "libohaudio.so" to match OHOS HAP DT_NEEDED.
add_library(ohaudio SHARED src/main/cpp/ohaudio_stub.c)

set_target_properties(ohaudio PROPERTIES
    OUTPUT_NAME "ohaudio"
    LINK_FLAGS "-Wl,-soname,libohaudio.so -nostartfiles -nostdlib"
)

# librawfile.z.so — OHOS RawFile native API bridge
# Provides OH_ResourceManager_* functions for reading HAP rawfile resources.
# Maps rawfile paths to the HAP extraction directory on the filesystem.
# SONAME must be "librawfile.z.so" to match OHOS HAP DT_NEEDED.
add_library(rawfile_z SHARED src/main/cpp/rawfile_bridge.cpp)

set_target_properties(rawfile_z PROPERTIES
    OUTPUT_NAME "rawfile.z"
    LINK_FLAGS "-Wl,-soname,librawfile.z.so -nostartfiles"
)

target_include_directories(rawfile_z PRIVATE
    ${CMAKE_SOURCE_DIR}/src/main/cpp/rawfile
)

target_link_libraries(rawfile_z PRIVATE log)

# libbundle_ndk.z.so — OHOS Bundle native API bridge
# Provides OH_NativeBundle_* functions for querying app info from module.json.
# SONAME must be "libbundle_ndk.z.so" to match OHOS HAP DT_NEEDED.
add_library(bundle_ndk_z SHARED src/main/cpp/bundle_bridge.c)

set_target_properties(bundle_ndk_z PROPERTIES
    OUTPUT_NAME "bundle_ndk.z"
    LINK_FLAGS "-Wl,-soname,libbundle_ndk.z.so -nostartfiles"
)

target_include_directories(bundle_ndk_z PRIVATE
    ${CMAKE_SOURCE_DIR}/src/main/cpp/bundle
)

# libsettings_napi.z.so — now built by ArkUI-X plugins/settings/build_settings.sh
# and synced via scripts/sync_arkui_x.sh

# ---------------------------------------------------------------------------
# OHOS NDK system-library stubs
#
# A HarmonyOS-built HAP links against OHOS system .so files that do not exist
# on Android.  Without them dlopen() fails with
#   library "libnative_window.so" not found: needed by ... in namespace
# and every HAP native library that depends on them stays unloaded.
#
# Each target below produces a real .so whose SONAME matches the OHOS name
# (libnative_window.so, libudmf.so, ...), so the Android linker can satisfy
# the DT_NEEDED entries of the HAP libraries.
#
# All entry points are fail-safe stubs (return 0/NULL).  They exist to make
# loading succeed, not to implement the feature.
# ---------------------------------------------------------------------------
set(HOA_OHOS_STUB_LIBS
    native_window:STUB_NATIVE_WINDOW
    native_image:STUB_NATIVE_IMAGE
    udmf:STUB_UDMF
    ace_ndk.z:STUB_ACE_NDK
    ohhidebug:STUB_HIDEBUG
    native_display_manager:STUB_DISPLAY_MANAGER
    native_vsync:STUB_VSYNC
    ability_access_control:STUB_ABILITY_ACCESS
    ability_runtime:STUB_ABILITY_RUNTIME
    ohbattery_info:STUB_BATTERY_INFO
    qos:STUB_QOS
)

# libhoa_compat.so — extra libc symbols the prebuilt libb.so does not export
# (atexit, __fd_chk).  Loaded with System.loadLibrary() before any HAP .so.
add_library(hoa_compat SHARED src/main/cpp/hoa_compat.c)
set_target_properties(hoa_compat PROPERTIES
    OUTPUT_NAME "hoa_compat"
    LINK_FLAGS "-Wl,-soname,libhoa_compat.so"
)

# libhoapastebd.so — API 20 pasteboard entry points.
# HAP libraries that import OH_Pasteboard_* have their DT_NEEDED
# "libpasteboard.so" rewritten to this name.  Both names are 16 bytes, which
# is required because .dynstr entries are patched in place.
add_library(hoa_paste SHARED src/main/cpp/pasteboard_api20.c)
set_target_properties(hoa_paste PROPERTIES
    OUTPUT_NAME "hoapastebd"
    LINK_FLAGS "-Wl,-soname,libhoapastebd.so -nostartfiles -nostdlib"
)

# libfileshare.so — minimal @ohos.fileshare NAPI module (OperationMode).
add_library(fileshare SHARED src/main/cpp/fileshare_napi.c)
set_target_properties(fileshare PROPERTIES
    OUTPUT_NAME "fileshare"
    LINK_FLAGS "-Wl,-soname,libfileshare.so"
)
target_link_libraries(fileshare PRIVATE dl)

# libvulkan.so — Vulkan shim for OHOS-built HAP libraries.
#
# libmobilegl.so has DT_NEEDED "libvulkan.so" AND imports vkCreateSurfaceOHOS,
# an OHOS-only extension that Android's real libvulkan.so does not export.
# Because the APK's own lib/arm64-v8a directory takes priority over
# /system/lib64 in the linker's search order, shipping our shim under the
# exact SONAME "libvulkan.so" (12 bytes — identical to the NEEDED string)
# makes it resolve without rewriting any ELF strings.  The shim dlopen()s the
# system libvulkan for every real entry point.
add_library(vulkan_ohos SHARED src/main/cpp/vulkan_ohos_shim.c)
set_target_properties(vulkan_ohos PROPERTIES
    OUTPUT_NAME "vulkan_ohos"
    LINK_FLAGS "-Wl,-soname,libvulkan_ohos.so"
)
target_link_libraries(vulkan_ohos PRIVATE dl)

foreach(hoa_stub_item IN LISTS HOA_OHOS_STUB_LIBS)
    string(REPLACE ":" ";" hoa_stub_pair "${hoa_stub_item}")
    list(GET hoa_stub_pair 0 hoa_stub_lib)
    list(GET hoa_stub_pair 1 hoa_stub_macro)
    string(REPLACE "." "_" hoa_stub_target "${hoa_stub_lib}")
    add_library(ohos_stub_${hoa_stub_target} SHARED src/main/cpp/ohos_ndk_stubs.c)
    target_compile_definitions(ohos_stub_${hoa_stub_target} PRIVATE ${hoa_stub_macro})
    set_target_properties(ohos_stub_${hoa_stub_target} PROPERTIES
        OUTPUT_NAME "${hoa_stub_lib}"
        LINK_FLAGS "-Wl,-soname,lib${hoa_stub_lib}.so -nostartfiles -nostdlib"
    )
endforeach()
