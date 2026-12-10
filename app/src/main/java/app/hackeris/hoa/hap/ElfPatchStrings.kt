package app.hackeris.hoa.hap

import java.io.File

/**
 * In-place DT_NEEDED string rewrites for HAP native libraries.
 *
 * HAP .so files often depend on OHOS system libraries that do not exist on
 * Android.  Some of them (libc.so, libpasteboard.so) are rewritten to a
 * compatible stand-in.  Because DT_NEEDED names live in the ELF .dynstr
 * section and are referenced by offset, a rewrite is only safe when the new
 * name has exactly the same byte length.
 *
 * This is a plain byte replacement rather than a full ELF walk: the names are
 * long enough to be unique inside a shared library.
 */
object ElfPatchStrings {

    fun replaceNeeded(path: String, oldName: String, newName: String): Boolean {
        if (oldName.length != newName.length) return false
        return replaceRaw(path, oldName, newName)
    }

    /**
     * Rewrite a LONGER DT_NEEDED name to a SHORTER one, padding the tail with
     * NUL bytes.  DT_NEEDED is stored as an offset into .dynstr and the
     * dynamic linker stops at the first NUL, so trailing NULs are harmless.
     *
     * e.g. "libc.so.6" (9 bytes, glibc) -> "libb.so\0\0"
     *      JNA's libjnidispatch*.so import libc.so.6, which neither bionic
     *      nor the 7-byte libb.so can satisfy otherwise.
     */
    fun replaceNeededShortened(path: String, oldName: String, newName: String): Boolean {
        if (newName.length > oldName.length) return false
        val padded = StringBuilder(oldName.length)
        padded.append(newName)
        repeat(oldName.length - newName.length) { padded.append('\u0000') }
        return replaceRaw(path, oldName, padded.toString())
    }

    private fun replaceRaw(path: String, oldName: String, newName: String): Boolean {
        return try {
            val file = File(path)
            val bytes = file.readBytes()
            val oldBytes = oldName.toByteArray(Charsets.US_ASCII)
            val newBytes = newName.toByteArray(Charsets.US_ASCII)
            if (oldBytes.size != newBytes.size) return false
            var replacements = 0
            var i = 0
            while (i <= bytes.size - oldBytes.size) {
                var match = true
                for (j in oldBytes.indices) {
                    if (bytes[i + j] != oldBytes[j]) {
                        match = false
                        break
                    }
                }
                if (match) {
                    System.arraycopy(newBytes, 0, bytes, i, newBytes.size)
                    replacements++
                    i += oldBytes.size
                } else {
                    i++
                }
            }
            if (replacements > 0) {
                file.writeBytes(bytes)
            }
            replacements > 0
        } catch (e: Exception) {
            false
        }
    }
}
s.size != newBytes.size) return false
            var replacements = 0
            var i = 0
            while (i <= bytes.size - oldBytes.size) {
                var match = true
                for (j in oldBytes.indices) {
                    if (bytes[i + j] != oldBytes[j]) {
                        match = false
                        break
                    }
                }
                if (match) {
                    System.arraycopy(newBytes, 0, bytes, i, newBytes.size)
                    replacements++
                    i += oldBytes.size
                } else {
                    i++
                }
            }
            if (replacements > 0) {
                file.writeBytes(bytes)
            }
            replacements > 0
        } catch (e: Exception) {
            false
        }
    }
}
