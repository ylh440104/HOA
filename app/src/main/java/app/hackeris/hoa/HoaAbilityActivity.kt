package app.hackeris.hoa

import android.app.ActivityManager
import android.os.Bundle
import android.util.Log
import ohos.stage.ability.adapter.StageActivity
import org.json.JSONObject
import java.io.File

open class HoaAbilityActivity : StageActivity() {

    override fun onCreate(savedInstanceState: Bundle?) {
        val bundleName = intent.getStringExtra("BUNDLE_NAME") ?: "app.hackeris.harmonyexample"
        val moduleName = intent.getStringExtra("MODULE_NAME") ?: "entry"
        val abilityName = intent.getStringExtra("ABILITY_NAME") ?: "EntryAbility"
        val slot = intent.getIntExtra("PROCESS_SLOT", -1)

        if (slot >= 0) {
            val contentDir = java.io.File(filesDir, "hap/$bundleName.$moduleName").absolutePath
            ProcessSlotManager.claimSlot(this, slot, contentDir)
            Log.e(TAG, "Process slot $slot claimed, PID=${android.os.Process.myPid()}, contentDir=$contentDir")
        }

        val instanceName = "$bundleName:$moduleName:$abilityName:"
        Log.e(TAG, "========== HoaAbilityActivity onCreate START ==========")
        Log.e(TAG, "bundleName=$bundleName, moduleName=$moduleName, abilityName=$abilityName")
        Log.e(TAG, "instanceName=$instanceName, slot=$slot")

        // Check if StageApplication init succeeded
        val app = applicationContext as? HoaApplication
        if (app != null && !app.initSuccess) {
            Log.e(TAG, "StageApplication init FAILED — ArkUI rendering will not work")
            Log.e(TAG, "  Error was: ${app.initError?.message}")
        }

        // Verify module exists before handing off to ArkUI-X runtime.
        // If the module is not found, the runtime creates a null stage and crashes
        // with StackOverflow in WindowViewSurface.onHoverEvent.
        if (!moduleExists(bundleName, moduleName)) {
            Log.e(TAG, "Module not found: bundleName=$bundleName, moduleName=$moduleName")
            Log.e(TAG, "  Checked: filesDir/hap/$bundleName.$moduleName/")
            android.widget.Toast.makeText(this, getString(R.string.toast_module_not_found, bundleName, moduleName), android.widget.Toast.LENGTH_LONG).show()
            finish()
            return
        }

        try {
            setInstanceName(instanceName)
            Log.e(TAG, "setInstanceName() OK")
        } catch (e: Exception) {
            Log.e(TAG, "setInstanceName() FAILED", e)
        }

        // Preload all .so files from the HAP libs directory so that
        // DT_NEEDED dependencies within the HAP resolve correctly.
        // Without this, libentry.so → libhelper.so fails because the
        // linker does not search the HAP extraction directory by default.
        preloadNativeDeps(bundleName, moduleName)

        try {
            super.onCreate(savedInstanceState)
            Log.e(TAG, "super.onCreate() completed — ArkUI rendering surface should be created")
            Log.e(TAG, "instanceId=${getInstanceId()}, instanceName=${getInstanceName()}")
        } catch (e: UnsatisfiedLinkError) {
            Log.e(TAG, "FATAL: Native library link error during Activity onCreate", e)
        } catch (e: Exception) {
            Log.e(TAG, "ERROR: Activity onCreate failed", e)
        }

        Log.e(TAG, "========== HoaAbilityActivity onCreate END ==========")
    }

    override fun onPostCreate(savedInstanceState: Bundle?) {
        super.onPostCreate(savedInstanceState)
        // Apply HAP metadata (title + icon) AFTER super.onCreate() so that
        // any title/task-description set by StageActivity is overwritten.
        applyWindowInsetsPadding()
        val bundleName = intent.getStringExtra("BUNDLE_NAME") ?: "app.hackeris.harmonyexample"
        val moduleName = intent.getStringExtra("MODULE_NAME") ?: "entry"
        val abilityName = intent.getStringExtra("ABILITY_NAME") ?: "EntryAbility"
        applyHapTaskDescription(bundleName, moduleName, abilityName)
    }

    override fun onResume() {
        Log.e(TAG, "onResume — UIAbility.onForeground() should fire")
        super.onResume()
    }

    override fun onPause() {
        Log.e(TAG, "onPause — UIAbility.onBackground() should fire")
        super.onPause()
    }

    // ================================================================
    // setRequestedOrientation — MIUI Activity-restart workaround
    // ================================================================
    //
    // Background:
    //   OHOS HAPs call setMainWindowOrientation(portrait/landscape/...)
    //   expecting a lightweight, non-destructive window-level change.
    //   The call chain is:
    //
    //     ArkTS: window.setMainWindowOrientation(portrait)
    //       → NAPI: JsWindow::OnSetPreferredOrientation
    //       → C++:  VirtualRSWindow::SetRequestedOrientation
    //       → JNI:  SubWindowManagerJni::RequestOrientation
    //       → Java: SubWindowManager.requestOrientation()
    //               → mRootActivity.setRequestedOrientation(...)
    //
    //   On standard Android, configChanges="orientation|screenSize" in the
    //   manifest means the Activity is NOT restarted — onConfigurationChanged
    //   fires instead.  On MIUI (Xiaomi), however, setRequestedOrientation()
    //   bypasses configChanges entirely: the OS destroys the Activity and
    //   cold-starts a new process.  isChangingConfigurations is false during
    //   this destroy, so it is indistinguishable from a "real" finish().
    //
    //   The process restart drops the entire ArkUI navigation stack and the
    //   user sees the HAP home page instead of the current page.  Example:
    //   BackdropBlurStyleTabBar in ui-examples — renders briefly then white
    //   screen (before this fix) or snaps back to home (with onDestroy fix
    //   alone).
    //
    // Workaround:
    //   We compare the device's current orientation (from Configuration) with
    //   the target orientation encoded in the requestedOrientation flag:
    //
    //     - Match (same orientation):  safe — forward to the real
    //       setRequestedOrientation().  Calling it with the already-active
    //       value is a no-op at the OS level and won't trigger a restart.
    //
    //     - Mismatch (real switch):  blocked — the MIUI restart would nuke
    //       the ArkUI runtime.  Log a warning so the limitation is visible.
    //
    //   Most HAP calls are of the "match" variety (e.g. a portrait HAP
    //   locking itself to portrait on an already-portrait device), so this
    //   handles the common case correctly.
    //
    // Long-term fix:
    //   SubWindowManager.java in ArkUI-X should avoid Activity-level
    //   setRequestedOrientation() and use a lower-level API (e.g.
    //   WindowManager / Display rotation) that doesn't trigger an Activity
    //   lifecycle transition on MIUI.
    // ================================================================
    override fun setRequestedOrientation(requestedOrientation: Int) {
        val config = resources.configuration
        val currentOrientation = config.orientation
        val targetOrientation = when (requestedOrientation) {
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_PORTRAIT,
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_REVERSE_PORTRAIT,
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT,
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_USER_PORTRAIT ->
                android.content.res.Configuration.ORIENTATION_PORTRAIT
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE,
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_REVERSE_LANDSCAPE,
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE,
            android.content.pm.ActivityInfo.SCREEN_ORIENTATION_USER_LANDSCAPE ->
                android.content.res.Configuration.ORIENTATION_LANDSCAPE
            else -> currentOrientation  // UNSPECIFIED, BEHIND, etc. — don't change
        }

        if (targetOrientation == currentOrientation) {
            Log.e(TAG, "setRequestedOrientation($requestedOrientation) — already in target orientation, forwarding")
            super.setRequestedOrientation(requestedOrientation)
        } else {
            Log.e(TAG, "setRequestedOrientation($requestedOrientation) — BLOCKED: " +
                "current=$currentOrientation target=$targetOrientation. " +
                "Would trigger MIUI Activity restart and lose ArkUI navigation state.")
        }
    }

    // ================================================================
    // onDestroy — only kill process on "real" destroy, not config changes
    // ================================================================
    //
    // Why we kill the process on destroy:
    //   Each HAP runs in an isolated process (:hap0–:hap9).  The ArkUI-X
    //   StageApplication / ResourceManager is process-global and
    //   AddResource() fails if called a second time with the same path.
    //   Killing the process guarantees a clean slate for the next launch.
    //
    // Why we DON'T kill on config changes:
    //   When isChangingConfigurations == true, the OS is destroying the
    //   Activity temporarily (e.g. physical device rotation) and will
    //   recreate it immediately in the same process.  Killing here would
    //   leave the user staring at a dead window.
    //
    // NOTE: setRequestedOrientation() on MIUI triggers a destroy with
    //       isChangingConfigurations == FALSE (see setRequestedOrientation
    //       override above).  That path is blocked before it reaches
    //       onDestroy, so this check alone was not sufficient — the
    //       setRequestedOrientation workaround is also required.
    // ================================================================
    override fun onDestroy() {
        Log.e(TAG, "onDestroy — UIAbility.onDestroy() should fire, isChangingConfigurations=$isChangingConfigurations")
        val slot = intent.getIntExtra("PROCESS_SLOT", -1)
        if (slot >= 0) {
            ProcessSlotManager.releaseSlot(this, slot)
            Log.e(TAG, "Process slot $slot released")
        }
        super.onDestroy()
        if (isChangingConfigurations) {
            Log.e(TAG, "onDestroy — skipping killProcess (config change, activity will be recreated)")
            return
        }
        android.os.Process.killProcess(android.os.Process.myPid())
    }

    // Apply Android system window insets (status bar, navigation bar) as
    // padding on the root content view so ArkUI content doesn't render under
    // the system bars.  Without this, HAPs using expandSafeArea(TOP) bleed
    // into the status bar and become unreadable / unclickable.
    private fun applyWindowInsetsPadding() {
        // Pick up the activity's window background colour and apply it to the
        // status bar and navigation bar so they blend with the HAP's own UI
        // background instead of showing the system-default colour.
        val ta = theme.obtainStyledAttributes(intArrayOf(android.R.attr.windowBackground))
        val bgDrawable = ta.getDrawable(0)
        ta.recycle()
        if (bgDrawable is android.graphics.drawable.ColorDrawable) {
            val bgColor = bgDrawable.color
            window.statusBarColor = bgColor
            window.navigationBarColor = bgColor
            // Choose light/dark status bar icons based on background luminance
            val luminance = 0.299 * android.graphics.Color.red(bgColor) +
                            0.587 * android.graphics.Color.green(bgColor) +
                            0.114 * android.graphics.Color.blue(bgColor)
            val insetsController = androidx.core.view.WindowInsetsControllerCompat(window, window.decorView)
            insetsController.isAppearanceLightStatusBars = luminance > 128
        }

        val rootView = window.decorView.findViewById<android.view.View>(android.R.id.content)
        if (rootView != null) {
            androidx.core.view.ViewCompat.setOnApplyWindowInsetsListener(rootView) { view, insets ->
                val statusBars = insets.getInsets(androidx.core.view.WindowInsetsCompat.Type.statusBars())
                view.setPadding(0, statusBars.top, 0, 0)
                insets
            }
        }
    }

    override fun onBackPressed() {
        Log.e(TAG, "onBackPressed")
        super.onBackPressed()
    }

    // ============================================================
    // Apply the HAP's app name and icon to the Android Activity,
    // so the task switcher / recents screen shows the HAP identity
    // rather than the host app's "HOA" label and launcher icon.
    // ============================================================
    //
    // Limitations (by design — kept simple intentionally):
    //
    //   1. Title: String resources referenced by module.json (e.g.
    //      "$string:app_name") are stored in the binary resources.index.
    //      Without a parser for that format, the actual display string
    //      is not accessible.  We fall back to using the bundleName,
    //      which is always available and human-recognisable for most
    //      real-world HAPs (e.g. "top.wangchenyan.wanharmony" →
    //      "wanharmony" or "top.wangchenyan.wanharmony").
    //
    //   2. Icon:  Resource references like "$media:icon" are resolved
    //      by scanning resources/base/media/ for {name}.{ext}.  Only
    //      the "base" density bucket is checked.  HAPs that place the
    //      icon exclusively in density-specific directories (e.g.
    //      resources/xxxhdpi/media/) will not be matched.  SVG icons
    //      are skipped because Android cannot decode them natively.
    //
    //   3. The icon loaded here is used for the task-switcher thumbnail
    //      only.  It does NOT change the launcher icon (the host APK
    //      icon remains) and does NOT affect the splash / start-window
    //      shown during cold start.
    //
    private fun applyHapTaskDescription(
        bundleName: String, moduleName: String, abilityName: String
    ) {
        val fullModuleName = "$bundleName.$moduleName"
        val moduleJsonFile = File(filesDir, "hap/$fullModuleName/module.json")
        if (!moduleJsonFile.exists()) {
            setTitle(bundleName)
            return
        }

        var displayName = bundleName

        try {
            val json = JSONObject(moduleJsonFile.readText())

            // Prefer the app.label from module.json.
            val appObj = json.optJSONObject("app")
            val rawLabel = appObj?.optString("label", "") ?: ""
            if (rawLabel.isNotBlank()) {
                if (rawLabel.startsWith("\$string:")) {
                    val key = rawLabel.removePrefix("\$string:")
                    val moduleDir = File(filesDir, "hap/$fullModuleName")
                    val resolved = app.hackeris.hoa.hap.HapBundleLoader.parseStringFromIndex(moduleDir, key)
                    if (resolved != null) displayName = resolved
                } else {
                    displayName = rawLabel
                }
            }
        } catch (e: Exception) {
            Log.e(TAG, "applyHapTaskDescription failed", e)
        }

        val bitmap = app.hackeris.hoa.hap.HapBundleLoader.loadHapIcon(
            File(filesDir, "hap/$fullModuleName")
        )

        setTitle(displayName)
        @Suppress("DEPRECATION")
        if (bitmap != null) {
            setTaskDescription(ActivityManager.TaskDescription(displayName, bitmap))
        } else {
            setTaskDescription(ActivityManager.TaskDescription(displayName))
        }
        Log.e(TAG, "applyHapTaskDescription: title=$displayName icon=${bitmap != null}")
    }

    // ============================================================
    // Preload all .so files from the HAP libs directory.
    //
    // HAP .so files that DT_NEEDED other .so files in the same HAP
    // (e.g. libentry.so → libhelper.so) can't resolve those deps
    // because the linker does not search the extraction directory.
    //
    // By loading all .so files via System.load() before ArkUI-X
    // dlopen's the main module, every dependency is already in
    // memory and DT_NEEDED resolution succeeds by refcount bump.
    //
    // Files whose own deps are not yet satisfied will fail (caught);
    // they will be loaded later by ArkUI-X once their deps are met.
    // ============================================================
    private fun preloadNativeDeps(bundleName: String, moduleName: String) {
        val fullModuleName = "$bundleName.$moduleName"
        val libsDir = File(filesDir, "hap/$fullModuleName/libs")
        if (!libsDir.isDirectory) {
            Log.e(TAG, "preloadNativeDeps: libs dir not found at $libsDir")
            return
        }

        val nativeAbi = android.os.Build.SUPPORTED_ABIS[0]
        // Libraries that must NOT be loaded eagerly.
        //
        // preloadNativeDeps() runs before ArkUI-X creates the StageAbility, so a
        // library that aborts in its own initializer kills the whole HAP process
        // before any UI exists.  libSDL2.so does exactly that: it calls abort()
        // from its init assertion (SIGABRT at libSDL2.so+0x21f90) when it is
        // loaded outside a real SDL host.  It is only needed later, by the
        // Java/JVM side (libjamepad / libsdl2gdx), so it is loaded lazily.
        val eagerLoadSkip = setOf(
            "libSDL2.so",
            "libSDL3.so",
            "libsdl2gdx.so",
            "libjamepad.so"
        )
        val soFiles = libsDir.walkTopDown()
            .filter { it.isFile && it.extension == "so" && it.parentFile?.name == nativeAbi }
            .filter { it.name !in eagerLoadSkip }
            .toList()

        if (soFiles.isEmpty()) {
            Log.e(TAG, "preloadNativeDeps: no .so files found")
            return
        }

        // Patch every .so's RUNPATH to "$ORIGIN" as a best-effort fix.
        // HAPs built without RUNPATH (CMAKE_SKIP_RPATH TRUE) have none;
        // topological dependency loading in nativeLoad handles those.
        for (soFile in soFiles) {
            val patched = app.hackeris.hoa.hap.ElfPatcher.patchRunpath(soFile.absolutePath)
            if (patched) {
                Log.e(TAG, "preloadNativeDeps: RUNPATH→\$ORIGIN ${soFile.name}")
            }
            // libentry / libglfw import the API 20 pasteboard entry points
            // (OH_Pasteboard_*), but the prebuilt libpasteboard.so only ships
            // the older NAPI surface.  Rewrite DT_NEEDED to our own stub.
            // "libpasteboard.so" and "libhoapastebd.so" are both 16 bytes,
            // so the .dynstr string can be patched in place.
            if (app.hackeris.hoa.hap.ElfPatchStrings.replaceNeeded(
                    soFile.absolutePath, "libpasteboard.so", "libhoapastebd.so")) {
                Log.e(TAG, "preloadNativeDeps: DT_NEEDED libpasteboard.so→libhoapastebd.so in ${soFile.name}")
            }
            // JNA's libjnidispatch*.so are glibc-targeted and import
            // "libc.so.6" (glibc).  Point it at bionic libc.so, which has every
            // libc symbol JNA needs (memcpy, strlen, ...).
            if (app.hackeris.hoa.hap.ElfPatchStrings.replaceNeededShortened(
                    soFile.absolutePath, "libc.so.6", "libc.so")) {
                Log.e(TAG, "preloadNativeDeps: DT_NEEDED libc.so.6→libc.so in ${soFile.name}")
            }
            // libmobilegl.so imports the whole Vulkan surface AND vkCreateSurfaceOHOS,
            // an OHOS-only extension Android's libvulkan.so does not export.
            // The APK ships its own libvulkan.so shim (see CMakeLists.txt),
            // which re-exports every entry point to the system implementation
            // and maps CreateSurfaceOHOS onto vkCreateAndroidSurfaceKHR — so
            // no DT_NEEDED rewrite is needed here.
        }
        // Preload the Vulkan shim so libmobilegl finds libvulkan.so already
        // resolved (our copy takes precedence over /system/lib64).
        try {
            System.loadLibrary("vulkan_ohos")
            Log.e(TAG, "preloadNativeDeps: preloaded libvulkan_ohos.so shim")
        } catch (t: Throwable) {
            Log.w(TAG, "preloadNativeDeps: libvulkan shim unavailable: ${t.message}")
        }

        // ArkUI-X resolves rawfile paths against
        //   <filesDir>/sys/systemres/resources/rawfile/<name>
        // instead of the HAP's own resources directory.  Without this link
        // every RawFile read fails:
        //   FindRawFile path to realpath error:
        //     path=.../systemres/resources/rawfile/runtime-catalog/builtin.json
        //     errno=2
        // and AMCL's launcher then reports
        //   JDK 状态检查暂不可用: 无法检查 JDK 恢复状态
        // because it cannot read runtime-catalog/{builtin,origin,trusted-keys}.json
        // nor cacert.pem.  Point systemres/rawfile at the running HAP module.
        linkSystemResRawfile(bundleName, moduleName)

        // With RUNPATH=$ORIGIN the linker can walk DT_NEEDED chains
        // transitively, so topological order no longer matters.
        // Still do multi-pass for robustness in case some .so files
        // have non-trivial dependency shapes.
        Log.e(TAG, "preloadNativeDeps: found ${soFiles.size} .so file(s)")
        var remaining = soFiles.toMutableList()
        var pass = 0
        while (remaining.isNotEmpty()) {
            pass++
            var progress = false
            val iter = remaining.iterator()
            while (iter.hasNext()) {
                val soFile = iter.next()
                val ret = app.hackeris.hoa.hap.ElfPatcher.nativeLoad(soFile.absolutePath)
                if (ret == 0) {
                    iter.remove()
                    progress = true
                    Log.e(TAG, "preloadNativeDeps: loaded ${soFile.name} (pass $pass)")
                    // Patch GOT entries to redirect sigaction to libb.so bridge
                    val n = app.hackeris.hoa.hap.ElfPatcher.patchGot(soFile.absolutePath)
                    if (n > 0) Log.e(TAG, "preloadNativeDeps: patched $n sigaction GOT entries in ${soFile.name}")
                } else {
                    Log.w(TAG, "preloadNativeDeps: FAILED ${soFile.name} (nativeLoad returned $ret)")
                }
            }
            if (!progress) break
        }

        if (remaining.isNotEmpty()) {
            Log.w(TAG, "preloadNativeDeps: ${remaining.size} .so(s) still unresolved after $pass passes: ${remaining.map { it.name }}")
        }
    }

    /**
     * ArkUI-X builds rawfile paths from the *system* resource dir:
     *
     *   <filesDir>/sys/systemres/resources/rawfile/<name>
     *
     * while a HAP keeps its rawfiles next to its own module:
     *
     *   <filesDir>/hap/<bundle>.<module>/resources/rawfile/<name>
     *
     * Without the link every RawFile read fails with errno=2 and AMCL's
     * launcher cannot read runtime-catalog/{builtin,origin,trusted-keys}.json
     * or cacert.pem, so it reports
     *   "JDK 状态检查暂不可用: 无法检查 JDK 恢复状态"
     * and never reaches its main screen.  A symlink bridges the two layouts.
     */
    private fun linkSystemResRawfile(bundleName: String, moduleName: String) {
        val hapRawfile = File(filesDir, "hap/$bundleName.$moduleName/resources/rawfile")
        if (!hapRawfile.isDirectory) {
            Log.w(TAG, "linkSystemResRawfile: no rawfile dir at $hapRawfile")
            return
        }
        val sysResDir = File(filesDir, "sys/systemres/resources")
        if (!sysResDir.isDirectory) {
            Log.w(TAG, "linkSystemResRawfile: no systemres dir at $sysResDir")
            return
        }
        val link = File(sysResDir, "rawfile")
        try {
            // Drop a previous link (it may point at another module's rawfile).
            if (link.exists() || isSymlink(link)) {
                link.delete()
            }
            android.system.Os.symlink(hapRawfile.absolutePath, link.absolutePath)
            Log.e(TAG, "linkSystemResRawfile: $link -> ${hapRawfile.absolutePath}")
        } catch (t: Throwable) {
            Log.w(TAG, "linkSystemResRawfile failed: ${t.message}")
        }
    }

    private fun isSymlink(f: File): Boolean = try {
        android.system.Os.lstat(f.absolutePath).st_mode and android.system.OsConstants.S_IFMT ==
            android.system.OsConstants.S_IFLNK
    } catch (t: Throwable) {
        false
    }

    private fun moduleExists(bundleName: String, moduleName: String): Boolean {
        // Check app data dir: filesDir/hap/$bundleName.$moduleName/
        val fullName = "$bundleName.$moduleName"
        val dynamicDir = java.io.File(filesDir, "hap/$fullName")
        if (dynamicDir.isDirectory && dynamicDir.listFiles()?.isNotEmpty() == true) return true

        return false
    }


    companion object {
        private const val TAG = "HOA.Ability"
    }
}
