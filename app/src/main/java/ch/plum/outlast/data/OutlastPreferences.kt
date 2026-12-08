package ch.plum.outlast.data

import android.content.Context
import android.content.SharedPreferences
import java.io.File

enum class ResolutionPreset(
    val modeIndex: Int,
    val width: Int,
    val height: Int
) {
    PERFORMANCE(0, 1280, 720),
    STANDARD(1, 1600, 900),
    HIGH(2, 1920, 1080);

    companion object {
        fun fromMode(mode: Int): ResolutionPreset =
            entries.firstOrNull { it.modeIndex == mode } ?: PERFORMANCE
    }
}

data class LaunchConfig(
    val resolution: ResolutionPreset = ResolutionPreset.PERFORMANCE,
    val skipMovies: Boolean = false,
    val touchOverlay: Boolean = true
)

class OutlastPreferences(private val context: Context) {
    private val prefs: SharedPreferences =
        context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    fun loadConfig(): LaunchConfig {
        val mode = prefs.getInt(PREF_RES_MODE, 0).coerceIn(0, 2)
        return LaunchConfig(
            resolution = ResolutionPreset.fromMode(mode),
            skipMovies = prefs.getBoolean(PREF_SKIP_MOVIES, false),
            touchOverlay = prefs.getBoolean(PREF_TOUCH_OVERLAY, true)
        )
    }

    fun setResolution(preset: ResolutionPreset) {
        prefs.edit().putInt(PREF_RES_MODE, preset.modeIndex).apply()
    }

    fun setSkipMovies(skip: Boolean) {
        prefs.edit().putBoolean(PREF_SKIP_MOVIES, skip).apply()
    }

    fun setTouchOverlay(enabled: Boolean) {
        prefs.edit().putBoolean(PREF_TOUCH_OVERLAY, enabled).apply()
    }

    fun ensureDirectories() {
        importDir().mkdirs()
        userDir().mkdirs()
    }

    fun importDir(): File = File(context.getExternalFilesDir(null), "game")

    fun obbDir(): File? = context.obbDir

    fun userDir(): File = File(context.getExternalFilesDir(null), "user")

    fun activeGameDir(): File {
        val imp = importDir()
        if (GameImporter.isInstalled(imp)) return imp
        val obb = obbDir()
        if (obb != null && GameImporter.isInstalled(obb)) return obb
        return imp
    }

    companion object {
        const val PREFS_NAME = "outlast"
        const val PREF_RES_MODE = "res_mode"
        const val PREF_SKIP_MOVIES = "skip_movies"
        const val PREF_TOUCH_OVERLAY = "touch_overlay"
    }
}
