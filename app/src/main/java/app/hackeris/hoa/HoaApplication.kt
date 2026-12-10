package app.hackeris.hoa

import android.webkit.WebView
import app.hackeris.hoa.logging.LogWriter
import ohos.stage.ability.adapter.StageApplication
import ohos.stage.ability.adapter.StageApplicationDelegate
import java.io.File

class HoaApplication : StageApplication() {

    var initSuccess = false
        private set

    var initError: Throwable? = null
        private set

    override fun onCreate() {
        LogWriter.init(getExternalFilesDir(null) ?: filesDir)
        LogWriter.e(TAG, "========== HOA Application onCreate START ==========")
        LogWriter.e(TAG, "Process: ${android.os.Process.myPid()}  Name: ${currentProcessName()}")

        // Only initialize the ArkUI-X runtime (libarkui_android.so, ~79 MB) in
        // HAP worker processes (":hap*").  The main process only hosts
        // MainActivity and does not need the native engine at all.
        // This shaves ~1-2 s off the cold-start time of the launcher activity.
        if (isHapProcess()) {
            LogWriter.e(TAG, "HAP process detected — initializing ArkUI-X runtime")
            initArkUIX()
        } else {
            LogWriter.e(TAG, "Main process — skipping ArkUI-X init (not needed for launcher)")
            // Load libb.so (musl ABI bridge) even in the main process.
            // HapInstaller (which runs in the main process) needs the ELF
            // patching JNI that lives in libb.so.
            try {
                System.loadLibrary("b")
                LogWriter.e(TAG, "System.loadLibrary(\"b\") — SUCCESS (main process)")
            } catch (e: UnsatisfiedLinkError) {
                LogWriter.e(TAG, "System.loadLibrary(\"b\") — FAILED (main process)", e)
            }
            initSuccess = true   // main process is always "ready"
        }

        LogWriter.e(TAG, "========== HOA Application onCreate END ==========")
    }

    private fun initArkUIX() {
        // Android 10+ requires setDataDirectorySuffix for WebView multi-process.
        // Without this, the second HAP process that creates a WebView gets a
        // white screen because the WebView rendering engine data directory is
        // locked by the first process.  Each process gets its own suffix so
        // they can coexist.  Colon (:) in process names is replaced with '_'.
        val suffix = currentProcessName().replace(':', '_')
        try {
            WebView.setDataDirectorySuffix(suffix)
            LogWriter.i(TAG, "WebView.setDataDirectorySuffix(\"$suffix\") — OK")
        } catch (e: Exception) {
            LogWriter.e(TAG, "WebView.setDataDirectorySuffix(\"$suffix\") — FAILED", e)
        }

        // Load musl ABI bridge (libb.so) FIRST — it must be in the linker
        // namespace before any HAP .so files load, so musl symbols resolve
        // through libb.so instead of bionic libc.so.
        try {
            System.loadLibrary("b")
            LogWriter.e(TAG, "System.loadLibrary(\"b\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"b\") — FAILED", e)
        }

        // Load the extra libc shims (atexit, __fd_chk) that the prebuilt
        // libb.so does not export.  HapInstaller rewrites DT_NEEDED
        // libc.so -> libb.so, so any libc symbol libb.so lacks makes the
        // HAP .so fail to dlopen ("cannot locate symbol \"atexit\"").
        try {
            System.loadLibrary("hoa_compat")
            applyProxyEnvIfAvailable()
            LogWriter.e(TAG, "System.loadLibrary(\"hoa_compat\") — SUCCESS")

        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"hoa_compat\") — FAILED", e)
        }

        // Try explicit native library load first for better error reporting
        try {
            System.loadLibrary("arkui_android")
            LogWriter.e(TAG, "System.loadLibrary(\"arkui_android\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"arkui_android\") — FAILED", e)
            LogWriter.e(TAG, "  nativeLibraryDir: ${applicationInfo.nativeLibraryDir}")
            val libFile = java.io.File(applicationInfo.nativeLibraryDir, "libarkui_android.so")
            LogWriter.e(TAG, "  libarkui_android.so exists: ${libFile.exists()}, size: ${if (libFile.exists()) libFile.length() else 0}")
            initError = e
        }

        // Pre-load HDS (Huawei Design System) stub so its NAPI module
        // "hds.hdsBaseComponent" is registered before any HAP tries to
        // import "@hms:hds.hdsBaseComponent".
        try {
            System.loadLibrary("hms_hds")
            LogWriter.e(TAG, "System.loadLibrary(\"hms_hds\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"hms_hds\") — FAILED", e)
        }

        // Pre-load HMS Security stubs so NAPI modules "security.deviceCertificate",
        // "core.AAID", and "security.safetyDetect" are registered before any HAP
        // tries to import them.
        try {
            System.loadLibrary("hms_security")
            LogWriter.e(TAG, "System.loadLibrary(\"hms_security\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"hms_security\") — FAILED", e)
        }

        // Pre-load HMS Push stubs so NAPI modules "core.push.pushService"
        // and "core.push.pushCommon" are registered before any HAP
        // tries to import them.
        try {
            System.loadLibrary("hms_push")
            LogWriter.e(TAG, "System.loadLibrary(\"hms_push\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"hms_push\") — FAILED", e)
        }

        // Pre-load HMS Account stub so NAPI module "core.account.extendservice"
        // is registered before any HAP tries to import it.
        try {
            System.loadLibrary("hms_account")
            LogWriter.e(TAG, "System.loadLibrary(\"hms_account\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"hms_account\") — FAILED", e)
        }

        // Pre-load HMS IAP + Payment stubs so NAPI modules "core.iap"
        // and "core.payment.paymentService" are registered before any HAP
        // tries to import them.
        try {
            System.loadLibrary("hms_iap")
            LogWriter.e(TAG, "System.loadLibrary(\"hms_iap\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"hms_iap\") — FAILED", e)
        }

        // Pre-load @kit.ShareKit stub so NAPI module "collaboration.systemShare"
        // is registered before any HAP tries to import it.
        try {
            System.loadLibrary("hms_share")
            LogWriter.e(TAG, "System.loadLibrary(\"hms_share\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"hms_share\") — FAILED", e)
        }

        // ArkUI Component bridge — registers NAPI module "ohos.arkui.component"
        // so HAPs can import framework global ES values (BottomTabBarStyle etc.)
        // from @kit.ArkUI.  Must be loaded before HAP code references them.
        try {
            System.loadLibrary("arkui_component")
            LogWriter.e(TAG, "System.loadLibrary(\"arkui_component\") — SUCCESS")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "System.loadLibrary(\"arkui_component\") — FAILED", e)
        }

        // ——— HOA: redirect storage (Preferences/RDB/KV Store) to per-HAP dir ———
        // By default ArkUI-X sets filesDir to the app-level path so all HAPs
        // share files/preference/, files/database/, etc.  We override with the
        // HAP module directory so each HAP gets its own isolated data sandbox.
        redirectStorageToHapModule()
        ensureSystemDirAlias()

        try {
            super.onCreate()
            initSuccess = true
            LogWriter.e(TAG, "StageApplication.onCreate() completed successfully")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "FATAL: UnsatisfiedLinkError during StageApplication.onCreate()", e)
            initError = e
        } catch (e: Exception) {
            LogWriter.e(TAG, "FATAL: StageApplication.onCreate() failed", e)
            initError = e
        }

        // Enable OHOS HAP mode AFTER super.onCreate() because the JNI methods
        // (including nativeSetOhosHapMode) are registered lazily by
        // AppModeConfig.nativeInitAppMode() → StageJniRegistry::Register().
        try {
            StageApplication.setOhosHapMode(true)
            LogWriter.e(TAG, "setOhosHapMode(true) OK")
        } catch (e: UnsatisfiedLinkError) {
            LogWriter.e(TAG, "setOhosHapMode not available in current .so — patches inactive", e)
        }
    }

    private fun isHapProcess(): Boolean {
        val name = currentProcessName()
        return name.contains(":hap")
    }

    /**
     * Redirect ArkUI-X storage (Preferences, RDB, KV Store) from the shared
     * app-level filesDir to the per-HAP module directory.
     *
     * Without this, all HAPs share files/preference/, files/database/, etc.
     * and a store named "settings" in two different HAPs would conflict.
     *
     * Called BEFORE [super.onCreate] so that createStagePath() picks up
     * the HAP-specific data directory.
     */
    private fun redirectStorageToHapModule() {
        val procName = currentProcessName()
        val slot = extractSlot(procName)
        if (slot < 0) {
            LogWriter.w(TAG, "redirectStorageToHapModule: cannot parse slot from '$procName'")
            return
        }

        val contentDir = ProcessSlotManager.getContentDir(this, slot)
        if (contentDir == null) {
            LogWriter.w(TAG, "redirectStorageToHapModule: no contentDir for slot $slot — " +
                "slot may not have been allocated with contentDir yet")
            return
        }

        // Ensure storage subdirectories exist under the HAP module dir
        for (sub in arrayOf("temp", "files", "preference", "database", "cache")) {
            File(contentDir, sub).mkdirs()
        }

        StageApplicationDelegate.sModuleDataDir = contentDir
        try {
            NativeEnv.set("HOA_HAP_ROOT", contentDir.absolutePath)
            LogWriter.e(TAG, "HOA_HAP_ROOT=" + contentDir.absolutePath)
        } catch (t: Throwable) {
            LogWriter.w(TAG, "set HOA_HAP_ROOT failed: " + t.message)
        }
        LogWriter.e(TAG, "redirectStorageToHapModule: data dir → $contentDir")
    }

    /**
     * ArkUI-X resolves the system-resource directory as <filesDir>/files when
     * the per-HAP storage redirect is active (see
     * StageApplicationDelegate.setSystemFilesDir(appFilesDir + FILES_DIR)),
     * while Preload unpacks assets/sys into <filesDir>/sys.
     *
     * Without this alias the runtime looks for statemanagement.abc under
     * <filesDir>/files/systemres/abc, finds nothing, never installs the V2
     * state-management globals, and ArkTS code fails with:
     *   ReferenceError: Observed is not defined
     *
     * A symlink keeps both paths identical without duplicating ~42 MB.
     */
    /**
     * Publish http_proxy / https_proxy / all_proxy for the HAP process.
     *
     * ArkUI-X's @ohos.net.http (libcurl) resolves hostnames itself instead of
     * asking bionic, so on Android every request fails with
     *   [DnsFail] Could not resolve hostname
     * and AMCL cannot download its runtime (LWJGL, JDK, runtime-catalog).
     *
     * libcurl honours the standard proxy variables, and routing through a
     * local HTTP proxy also hands name resolution to the proxy.  We probe the
     * usual local proxy ports and set the variables on first hit.
     */
    private fun applyProxyEnvIfAvailable() {
        // The probe must NOT run on the main thread: Android throws
        // NetworkOnMainThreadException for any socket connect there, which is
        // why the first version always reported "no local HTTP proxy found".
        val candidates = intArrayOf(7890, 7891, 10809, 10808, 1080, 8889, 8080)
        var port: Int? = null
        val worker = Thread {
            port = candidates.firstOrNull { p ->
                try {
                    java.net.Socket().use { s ->
                        s.connect(java.net.InetSocketAddress("127.0.0.1", p), 800)
                        true
                    }
                } catch (t: Throwable) {
                    false
                }
            }
        }
        worker.start()
        worker.join(3000)

        val found = port
        if (found == null) {
            LogWriter.w(TAG, "applyProxyEnv: no local HTTP proxy found")
            return
        }
        val url = "http://127.0.0.1:$found"
        try {
            NativeEnv.set("http_proxy", url)
            NativeEnv.set("https_proxy", url)
            NativeEnv.set("HTTP_PROXY", url)
            NativeEnv.set("HTTPS_PROXY", url)
            NativeEnv.set("all_proxy", url)
            NativeEnv.set("no_proxy", "127.0.0.1,localhost")
            LogWriter.e(TAG, "applyProxyEnv: proxy=$url applied")
        } catch (t: Throwable) {
            LogWriter.w(TAG, "applyProxyEnv failed: ${t.message}")
        }
    }

    private fun ensureSystemDirAlias() {
        val real = File(filesDir, "sys")
        val alias = File(filesDir, "files")
        if (alias.exists()) return
        try {
            android.system.Os.symlink(real.absolutePath, alias.absolutePath)
            LogWriter.e(TAG, "ensureSystemDirAlias: ${alias.absolutePath} -> ${real.absolutePath}")
        } catch (e: Exception) {
            LogWriter.w(TAG, "ensureSystemDirAlias failed", e)
        }
    }

    /**
     * Extracts the current slot number from a process name like
     * "app.hackeris.hoa:hap3" → 3.  Returns -1 on failure.
     */
    private fun extractSlot(procName: String): Int {
        val idx = procName.lastIndexOf(":hap")
        if (idx < 0) return -1
        return procName.substring(idx + 4).toIntOrNull() ?: -1
    }

    private fun currentProcessName(): String {
        // ActivityManager.getRunningAppProcesses() works reliably on all API levels.
        val pid = android.os.Process.myPid()
        val manager = getSystemService(android.app.ActivityManager::class.java)
        manager?.runningAppProcesses?.forEach { info ->
            if (info.pid == pid) return info.processName
        }
        return "unknown"
    }

    companion object {
        private const val TAG = "HOA.App"
    }
}
