package ch.plum.outlast

import android.os.Bundle
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.rememberNavController
import ch.plum.outlast.runtime.OutlastInputBridge
import ch.plum.outlast.ui.LauncherScreen
import ch.plum.outlast.ui.LauncherViewModel
import ch.plum.outlast.ui.SessionScreen
import ch.plum.outlast.ui.theme.OutlastTheme
import kotlinx.serialization.Serializable

@Serializable
data object LauncherRoute

@Serializable
data object SessionRoute

class MainActivity : ComponentActivity() {
    private val viewModel: LauncherViewModel by viewModels()

    private var touchOverlayVisible by mutableStateOf(true)
    private var lastHardwareInputLabel by mutableStateOf<String?>(null)

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)

        setContent {
            OutlastTheme {
                val navController = rememberNavController()
                val uiState by viewModel.uiState.collectAsStateWithLifecycle()

                NavHost(
                    navController = navController,
                    startDestination = LauncherRoute
                ) {
                    composable<LauncherRoute> {
                        LauncherScreen(
                            uiState = uiState,
                            onSelectResolution = viewModel::selectResolution,
                            onSkipMoviesChanged = viewModel::setSkipMovies,
                            onTouchOverlayChanged = { enabled ->
                                viewModel.setTouchOverlay(enabled)
                                touchOverlayVisible = enabled
                            },
                            onImportUriSelected = viewModel::startImport,
                            onCancelImport = viewModel::cancelImport,
                            onLaunchSession = {
                                touchOverlayVisible = uiState.config.touchOverlay
                                lastHardwareInputLabel = null
                                navController.navigate(SessionRoute)
                            }
                        )
                    }
                    composable<SessionRoute> {
                        SessionScreen(
                            uiState = uiState,
                            touchOverlayVisible = touchOverlayVisible,
                            lastHardwareInputLabel = lastHardwareInputLabel,
                            onBackToLauncher = {
                                navController.popBackStack()
                            }
                        )
                    }
                }
            }
        }
    }

    override fun onResume() {
        super.onResume()
        viewModel.refreshState()
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (OutlastInputBridge.isControllerKeyEvent(event)) {
            if (touchOverlayVisible) {
                touchOverlayVisible = false
            }
            lastHardwareInputLabel = "GAMEPAD ${KeyEvent.keyCodeToString(event.keyCode)}"
        }
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        if ((event.source and InputDevice.SOURCE_JOYSTICK) != 0 &&
            event.action == MotionEvent.ACTION_MOVE &&
            OutlastInputBridge.hasActiveJoystickAxis(event)
        ) {
            if (touchOverlayVisible) {
                touchOverlayVisible = false
            }
            lastHardwareInputLabel = "JOYSTICK AXIS"
        }
        return super.dispatchGenericMotionEvent(event)
    }

    override fun dispatchTouchEvent(ev: MotionEvent): Boolean {
        if (!touchOverlayVisible &&
            ev.actionMasked == MotionEvent.ACTION_DOWN &&
            (ev.source and InputDevice.SOURCE_TOUCHSCREEN) != 0
        ) {
            touchOverlayVisible = true
            lastHardwareInputLabel = null
        }
        return super.dispatchTouchEvent(ev)
    }
}
