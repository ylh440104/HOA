package app.hackeris.hoa

/**
 * Thin wrapper over libhoa_compat's setenv hook.
 */
object NativeEnv {

    @JvmStatic
    external fun set(key: String, value: String)
}
