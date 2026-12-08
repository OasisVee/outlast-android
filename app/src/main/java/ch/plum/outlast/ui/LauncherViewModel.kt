package ch.plum.outlast.ui

import android.app.Application
import android.net.Uri
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import ch.plum.outlast.R
import ch.plum.outlast.data.GameImporter
import ch.plum.outlast.data.ImportProgress
import ch.plum.outlast.data.LaunchConfig
import ch.plum.outlast.data.OutlastPreferences
import ch.plum.outlast.data.PeSummary
import ch.plum.outlast.data.ResolutionPreset
import ch.plum.outlast.runtime.OutlastInputBridge
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

data class LauncherUiState(
    val config: LaunchConfig = LaunchConfig(),
    val isDataReady: Boolean = false,
    val activeGamePath: String = "",
    val importPath: String = "",
    val userPath: String = "",
    val statusMessage: String = "",
    val peSummary: PeSummary? = null,
    val isImporting: Boolean = false,
    val importProgress: ImportProgress? = null,
    val nativeRuntimeAvailable: Boolean = false
) {
    fun buildLaunchArguments(): List<String> = buildList {
        add(activeGamePath)
        add(userPath)
        add("-resx=${config.resolution.width}")
        add("-resy=${config.resolution.height}")
        if (config.skipMovies) add("-nostartupmovies")
    }
}

class LauncherViewModel(application: Application) : AndroidViewModel(application) {
    private val app = application
    private val prefs = OutlastPreferences(application)
    private var importJob: Job? = null

    private val _uiState = MutableStateFlow(LauncherUiState())
    val uiState: StateFlow<LauncherUiState> = _uiState.asStateFlow()

    init {
        prefs.ensureDirectories()
        refreshState()
    }

    fun refreshState() {
        viewModelScope.launch {
            val config = prefs.loadConfig()
            val importPath = prefs.importDir().absolutePath
            val userPath = prefs.userDir().absolutePath
            val (gameDir, ready, peSummary) = withContext(Dispatchers.IO) {
                val gd = prefs.activeGameDir()
                val installed = GameImporter.isInstalled(gd)
                val pe = if (installed) GameImporter.inspectPe(GameImporter.exeFile(gd)) else null
                Triple(gd, installed, pe)
            }
            val msg = if (ready) {
                app.getString(R.string.status_ready, gameDir.absolutePath)
            } else {
                app.getString(R.string.status_missing)
            }
            _uiState.update {
                it.copy(
                    config = config,
                    isDataReady = ready,
                    activeGamePath = gameDir.absolutePath,
                    importPath = importPath,
                    userPath = userPath,
                    statusMessage = msg,
                    peSummary = peSummary,
                    nativeRuntimeAvailable = OutlastInputBridge.hasNativeRuntime
                )
            }
        }
    }

    fun selectResolution(preset: ResolutionPreset) {
        prefs.setResolution(preset)
        _uiState.update { it.copy(config = it.config.copy(resolution = preset)) }
    }

    fun setSkipMovies(skip: Boolean) {
        prefs.setSkipMovies(skip)
        _uiState.update { it.copy(config = it.config.copy(skipMovies = skip)) }
    }

    fun setTouchOverlay(enabled: Boolean) {
        prefs.setTouchOverlay(enabled)
        _uiState.update { it.copy(config = it.config.copy(touchOverlay = enabled)) }
    }

    fun startImport(treeUri: Uri) {
        if (importJob?.isActive == true) return
        val destDir = prefs.importDir()
        val importer = GameImporter(app, destDir)

        _uiState.update {
            it.copy(
                isImporting = true,
                importProgress = ImportProgress(app.getString(R.string.import_scanning), 0L, 1L, 0L),
                statusMessage = app.getString(R.string.import_scanning)
            )
        }

        importJob = viewModelScope.launch {
            try {
                val result = importer.importTree(treeUri) { progress ->
                    val status = app.getString(
                        R.string.import_progress,
                        progress.currentFile,
                        progress.percent,
                        progress.megabytesPerSecond
                    )
                    _uiState.update {
                        it.copy(
                            importProgress = progress,
                            statusMessage = status
                        )
                    }
                }
                val gd = prefs.activeGameDir()
                val ready = withContext(Dispatchers.IO) { GameImporter.isInstalled(gd) }
                val pe = withContext(Dispatchers.IO) {
                    if (ready) GameImporter.inspectPe(GameImporter.exeFile(gd)) else null
                }
                _uiState.update {
                    it.copy(
                        isImporting = false,
                        importProgress = null,
                        isDataReady = ready,
                        activeGamePath = gd.absolutePath,
                        peSummary = pe,
                        statusMessage = result.message
                    )
                }
            } catch (_: CancellationException) {
                val ready = withContext(Dispatchers.IO) { GameImporter.isInstalled(prefs.activeGameDir()) }
                _uiState.update {
                    it.copy(
                        isImporting = false,
                        importProgress = null,
                        isDataReady = ready,
                        statusMessage = app.getString(R.string.import_cancelled)
                    )
                }
            }
        }
    }

    fun cancelImport() {
        importJob?.cancel()
    }
}
