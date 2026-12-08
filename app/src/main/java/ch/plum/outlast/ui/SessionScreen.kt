package ch.plum.outlast.ui

import androidx.activity.compose.BackHandler
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.minimumInteractiveComponentSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.ColorMatrix
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import ch.plum.outlast.R
import ch.plum.outlast.runtime.OutlastInputBridge
import ch.plum.outlast.ui.theme.AmberWarn
import ch.plum.outlast.ui.theme.BorderGlow
import ch.plum.outlast.ui.theme.NightBg
import ch.plum.outlast.ui.theme.NightSurface
import ch.plum.outlast.ui.theme.PhosphorGreen
import ch.plum.outlast.ui.theme.RecRed
import kotlin.math.hypot
import kotlin.math.roundToInt

@Composable
fun SessionScreen(
    uiState: LauncherUiState,
    touchOverlayVisible: Boolean,
    lastHardwareInputLabel: String?,
    onBackToLauncher: () -> Unit
) {
    var nightVisionEnabled by remember { mutableStateOf(true) }
    var camcorderRaised by remember { mutableStateOf(true) }
    var showMenuDialog by remember { mutableStateOf(false) }
    var lastInputEvent by remember { mutableStateOf("READY") }
    var lookOffset by remember { mutableStateOf(Offset.Zero) }
    val stickKeys = remember { BooleanArray(4) }

    BackHandler {
        if (showMenuDialog) {
            showMenuDialog = false
        } else {
            showMenuDialog = true
        }
    }

    fun dispatchStickKeys(nx: Float, ny: Float) {
        val states = booleanArrayOf(ny < -0.28f, nx < -0.28f, ny > 0.28f, nx > 0.28f)
        val scancodes = intArrayOf(
            OutlastInputBridge.SC_W,
            OutlastInputBridge.SC_A,
            OutlastInputBridge.SC_S,
            OutlastInputBridge.SC_D
        )
        val names = arrayOf("W", "A", "S", "D")
        for (i in 0..3) {
            if (stickKeys[i] != states[i]) {
                stickKeys[i] = states[i]
                OutlastInputBridge.sendKey(scancodes[i], states[i])
                if (states[i]) {
                    lastInputEvent = "KEY ${names[i]} DOWN"
                }
            }
        }
    }

    val nvMatrix = remember {
        ColorMatrix(
            floatArrayOf(
                0.2f, 0.55f, 0.1f, 0f, 0f,
                0.35f, 1.05f, 0.2f, 0f, 12f,
                0.1f, 0.35f, 0.1f, 0f, 0f,
                0f, 0f, 0f, 1f, 0f
            )
        )
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(Color(0xFF050806))
    ) {
        // Simulated viewport backdrop reflecting Night Vision & Camcorder look offset
        Image(
            painter = painterResource(id = R.drawable.img_nightvision_banner_1796688841716),
            contentDescription = null,
            contentScale = ContentScale.Crop,
            colorFilter = if (nightVisionEnabled) ColorFilter.colorMatrix(nvMatrix) else null,
            modifier = Modifier
                .fillMaxSize()
                .alpha(if (nightVisionEnabled) 0.42f else 0.22f)
        )

        Box(
            modifier = Modifier
                .fillMaxSize()
                .background(
                    Brush.radialGradient(
                        colors = listOf(
                            Color.Transparent,
                            Color(0xCC040705)
                        )
                    )
                )
        )

        // Camcorder viewfinder scanlines & crosshairs
        Canvas(modifier = Modifier.fillMaxSize()) {
            val step = 6.dp.toPx()
            var y = 0f
            while (y < size.height) {
                drawLine(
                    color = Color.Black.copy(alpha = 0.22f),
                    start = Offset(0f, y),
                    end = Offset(size.width, y),
                    strokeWidth = 1f
                )
                y += step
            }
            if (camcorderRaised) {
                val cx = size.width * 0.5f + (lookOffset.x * 0.15f).coerceIn(-60f, 60f)
                val cy = size.height * 0.5f + (lookOffset.y * 0.15f).coerceIn(-60f, 60f)
                val arm = 18.dp.toPx()
                val reticleColor = PhosphorGreen.copy(alpha = 0.55f)
                drawCircle(reticleColor, radius = 26.dp.toPx(), center = Offset(cx, cy), style = Stroke(1.5.dp.toPx()))
                drawLine(reticleColor, Offset(cx - arm, cy), Offset(cx - 8.dp.toPx(), cy), 1.5.dp.toPx())
                drawLine(reticleColor, Offset(cx + 8.dp.toPx(), cy), Offset(cx + arm, cy), 1.5.dp.toPx())
                drawLine(reticleColor, Offset(cx, cy - arm), Offset(cx, cy - 8.dp.toPx()), 1.5.dp.toPx())
                drawLine(reticleColor, Offset(cx, cy + 8.dp.toPx()), Offset(cx, cy + arm), 1.5.dp.toPx())
            }
        }

        // Right-half drag-to-look surface (behind HUD buttons)
        if (uiState.config.touchOverlay && touchOverlayVisible) {
            BoxWithConstraints(modifier = Modifier.fillMaxSize()) {
                val halfWidthPx = with(LocalDensity.current) { (maxWidth * 0.42f).toPx() }
                Box(
                    modifier = Modifier
                        .fillMaxSize()
                        .pointerInput(halfWidthPx) {
                            detectDragGestures(
                                onDragStart = { start ->
                                    if (start.x > halfWidthPx) {
                                        lastInputEvent = "LOOK START"
                                    }
                                },
                                onDrag = { change, dragAmount ->
                                    if (change.position.x > halfWidthPx) {
                                        change.consume()
                                        val dx = (dragAmount.x * 1.35f).roundToInt()
                                        val dy = (dragAmount.y * 1.35f).roundToInt()
                                        if (dx != 0 || dy != 0) {
                                            OutlastInputBridge.sendMouseRel(dx, dy)
                                            lookOffset += Offset(dx.toFloat(), dy.toFloat())
                                            lastInputEvent = "LOOK dx=$dx dy=$dy"
                                        }
                                    }
                                }
                            )
                        }
                )
            }
        }

        // Safe-drawing foreground HUD + diagnostic panel + touch overlay
        Box(
            modifier = Modifier
                .fillMaxSize()
                .windowInsetsPadding(WindowInsets.safeDrawing)
                .padding(14.dp)
        ) {
            // Top-left Camcorder REC + Resolution + Back button
            Row(
                modifier = Modifier.align(Alignment.TopStart),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                IconButton(
                    onClick = onBackToLauncher,
                    modifier = Modifier
                        .minimumInteractiveComponentSize()
                        .testTag("session_back_button")
                ) {
                    Icon(
                        imageVector = Icons.AutoMirrored.Rounded.ArrowBack,
                        contentDescription = stringResource(R.string.session_back_desc),
                        tint = PhosphorGreen
                    )
                }

                Surface(
                    color = NightBg.copy(alpha = 0.78f),
                    shape = RoundedCornerShape(8.dp),
                    border = BorderStroke(1.dp, BorderGlow)
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Box(
                            modifier = Modifier
                                .size(8.dp)
                                .background(RecRed, CircleShape)
                        )
                        Text(
                            text = "${stringResource(R.string.session_rec)} · ${uiState.config.resolution.width}×${uiState.config.resolution.height}",
                            style = MaterialTheme.typography.labelSmall,
                            color = PhosphorGreen
                        )
                    }
                }
            }

            // Center Runtime & ELF64 Diagnostic Card (shown when native JIT libs are absent)
            if (!uiState.nativeRuntimeAvailable) {
                Card(
                    modifier = Modifier
                        .align(Alignment.Center)
                        .widthIn(max = 480.dp)
                        .padding(horizontal = 8.dp),
                    shape = MaterialTheme.shapes.medium,
                    border = BorderStroke(1.dp, BorderGlow),
                    colors = CardDefaults.cardColors(containerColor = NightSurface.copy(alpha = 0.88f))
                ) {
                    Column(
                        modifier = Modifier.padding(16.dp),
                        verticalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Text(
                            text = stringResource(R.string.session_native_missing_title),
                            style = MaterialTheme.typography.titleMedium,
                            color = AmberWarn
                        )
                        Text(
                            text = stringResource(R.string.session_native_missing_body),
                            style = MaterialTheme.typography.bodySmall,
                            color = MaterialTheme.colorScheme.onSurface
                        )
                        Text(
                            text = stringResource(
                                if (nightVisionEnabled) R.string.session_nv_on else R.string.session_nv_off
                            ),
                            style = MaterialTheme.typography.labelSmall,
                            color = PhosphorGreen
                        )
                        Text(
                            text = stringResource(
                                if (touchOverlayVisible && uiState.config.touchOverlay) {
                                    R.string.session_touch_active
                                } else {
                                    R.string.session_gamepad_active
                                }
                            ),
                            style = MaterialTheme.typography.labelSmall,
                            color = MaterialTheme.colorScheme.secondary
                        )
                        Text(
                            text = uiState.peSummary?.let { pe ->
                                stringResource(
                                    R.string.session_pe_verified,
                                    pe.entryPointHex,
                                    pe.sectionCount
                                )
                            } ?: stringResource(R.string.session_pe_absent),
                            style = MaterialTheme.typography.bodySmall,
                            color = PhosphorGreen
                        )
                        Text(
                            text = "${stringResource(R.string.session_args_label)}: ${uiState.buildLaunchArguments().joinToString(" ")}",
                            style = MaterialTheme.typography.bodySmall,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                        Text(
                            text = stringResource(
                                R.string.session_input_log,
                                lastHardwareInputLabel ?: lastInputEvent
                            ),
                            style = MaterialTheme.typography.labelSmall,
                            color = PhosphorGreen
                        )
                    }
                }
            }

            // Touch Controls Overlay (auto-hides on physical gamepad input, restores on touch)
            AnimatedVisibility(
                visible = uiState.config.touchOverlay && touchOverlayVisible,
                enter = fadeIn(),
                exit = fadeOut(),
                modifier = Modifier.fillMaxSize()
            ) {
                Box(modifier = Modifier.fillMaxSize()) {
                    // Top-right CAM / NV / BAT / MENU row
                    Row(
                        modifier = Modifier.align(Alignment.TopEnd),
                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        OverlayControlButton(
                            label = stringResource(R.string.touch_bat),
                            testTag = "touch_bat_button",
                            onPressChange = { down ->
                                OutlastInputBridge.sendKey(OutlastInputBridge.SC_R, down)
                                if (down) lastInputEvent = "BAT (R)"
                            }
                        )
                        OverlayControlButton(
                            label = stringResource(R.string.touch_nv),
                            testTag = "touch_nv_button",
                            onPressChange = { down ->
                                OutlastInputBridge.sendKey(OutlastInputBridge.SC_F, down)
                                if (down) {
                                    nightVisionEnabled = !nightVisionEnabled
                                    lastInputEvent = "NV (F)"
                                }
                            }
                        )
                        OverlayControlButton(
                            label = stringResource(R.string.touch_cam),
                            testTag = "touch_cam_button",
                            onPressChange = { down ->
                                OutlastInputBridge.sendMouseButton(OutlastInputBridge.MOUSE_RIGHT, down)
                                if (down) {
                                    camcorderRaised = !camcorderRaised
                                    lastInputEvent = "CAM (RMB)"
                                }
                            }
                        )
                        OverlayControlButton(
                            label = stringResource(R.string.touch_menu),
                            testTag = "touch_menu_button",
                            onPressChange = { down ->
                                OutlastInputBridge.sendKey(OutlastInputBridge.SC_ESC, down)
                                if (down) {
                                    showMenuDialog = true
                                    lastInputEvent = "MENU (ESC)"
                                }
                            }
                        )
                    }

                    // Bottom-left Virtual Thumbstick -> WASD
                    VirtualThumbstick(
                        modifier = Modifier
                            .align(Alignment.BottomStart)
                            .padding(start = 8.dp, bottom = 8.dp),
                        onStickMoved = { nx, ny ->
                            dispatchStickKeys(nx, ny)
                        }
                    )

                    // Bottom-right FPS Action Cluster: RUN, USE, CR, JMP
                    Column(
                        modifier = Modifier
                            .align(Alignment.BottomEnd)
                            .padding(end = 4.dp, bottom = 4.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp),
                        horizontalAlignment = Alignment.End
                    ) {
                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            OverlayControlButton(
                                label = stringResource(R.string.touch_run),
                                testTag = "touch_run_button",
                                onPressChange = { down ->
                                    OutlastInputBridge.sendKey(OutlastInputBridge.SC_LSHIFT, down)
                                    if (down) lastInputEvent = "RUN (LSHIFT)"
                                }
                            )
                            OverlayControlButton(
                                label = stringResource(R.string.touch_use),
                                testTag = "touch_use_button",
                                onPressChange = { down ->
                                    OutlastInputBridge.sendKey(OutlastInputBridge.SC_E, down)
                                    if (down) lastInputEvent = "USE (E)"
                                }
                            )
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            OverlayControlButton(
                                label = stringResource(R.string.touch_crouch),
                                testTag = "touch_crouch_button",
                                onPressChange = { down ->
                                    OutlastInputBridge.sendKey(OutlastInputBridge.SC_LCTRL, down)
                                    if (down) lastInputEvent = "CROUCH (LCTRL)"
                                }
                            )
                            OverlayControlButton(
                                label = stringResource(R.string.touch_jump),
                                testTag = "touch_jump_button",
                                onPressChange = { down ->
                                    OutlastInputBridge.sendKey(OutlastInputBridge.SC_SPACE, down)
                                    if (down) lastInputEvent = "JUMP (SPACE)"
                                }
                            )
                        }
                    }
                }
            }
        }
    }

    if (showMenuDialog) {
        AlertDialog(
            onDismissRequest = { showMenuDialog = false },
            containerColor = NightSurface,
            titleContentColor = PhosphorGreen,
            textContentColor = MaterialTheme.colorScheme.onSurface,
            title = { Text(text = stringResource(R.string.session_menu_title)) },
            text = {
                Text(
                    text = "${uiState.config.resolution.width}×${uiState.config.resolution.height} · ${
                        stringResource(
                            if (nightVisionEnabled) R.string.session_nv_on else R.string.session_nv_off
                        )
                    }",
                    style = MaterialTheme.typography.bodyMedium
                )
            },
            confirmButton = {
                Button(
                    onClick = { showMenuDialog = false },
                    colors = ButtonDefaults.buttonColors(
                        containerColor = PhosphorGreen,
                        contentColor = MaterialTheme.colorScheme.onPrimary
                    )
                ) {
                    Text(stringResource(R.string.session_resume))
                }
            },
            dismissButton = {
                OutlinedButton(
                    onClick = {
                        showMenuDialog = false
                        onBackToLauncher()
                    },
                    border = BorderStroke(1.dp, BorderGlow),
                    colors = ButtonDefaults.outlinedButtonColors(contentColor = RecRed)
                ) {
                    Text(stringResource(R.string.session_exit))
                }
            }
        )
    }
}

@Composable
private fun VirtualThumbstick(
    modifier: Modifier = Modifier,
    onStickMoved: (nx: Float, ny: Float) -> Unit
) {
    val padSize = 132.dp
    val knobSize = 48.dp
    val maxRadiusPx = with(LocalDensity.current) { ((padSize - knobSize) * 0.5f).toPx() }
    var offsetX by remember { mutableFloatStateOf(0f) }
    var offsetY by remember { mutableFloatStateOf(0f) }

    Box(
        modifier = modifier
            .size(padSize)
            .background(Color(0x41142218), CircleShape)
            .pointerInput(maxRadiusPx) {
                detectDragGestures(
                    onDragEnd = {
                        offsetX = 0f
                        offsetY = 0f
                        onStickMoved(0f, 0f)
                    },
                    onDragCancel = {
                        offsetX = 0f
                        offsetY = 0f
                        onStickMoved(0f, 0f)
                    },
                    onDrag = { change, dragAmount ->
                        change.consume()
                        var nx = offsetX + dragAmount.x
                        var ny = offsetY + dragAmount.y
                        val dist = hypot(nx, ny)
                        if (dist > maxRadiusPx && dist > 0f) {
                            nx = nx * maxRadiusPx / dist
                            ny = ny * maxRadiusPx / dist
                        }
                        offsetX = nx
                        offsetY = ny
                        onStickMoved(nx / maxRadiusPx, ny / maxRadiusPx)
                    }
                )
            },
        contentAlignment = Alignment.Center
    ) {
        Canvas(modifier = Modifier.fillMaxSize()) {
            drawCircle(
                color = PhosphorGreen.copy(alpha = 0.48f),
                style = Stroke(width = 2.dp.toPx())
            )
        }
        Box(
            modifier = Modifier
                .offset { IntOffset(offsetX.roundToInt(), offsetY.roundToInt()) }
                .size(knobSize)
                .background(PhosphorGreen.copy(alpha = 0.55f), CircleShape)
        )
    }
}

@Composable
private fun OverlayControlButton(
    label: String,
    testTag: String,
    onPressChange: (Boolean) -> Unit
) {
    val interactionSource = remember { MutableInteractionSource() }
    val pressed by interactionSource.collectIsPressedAsState()

    androidx.compose.runtime.LaunchedEffect(pressed) {
        onPressChange(pressed)
    }

    Surface(
        onClick = {},
        interactionSource = interactionSource,
        shape = RoundedCornerShape(12.dp),
        color = if (pressed) Color(0xCC213F27) else Color(0x8C121E16),
        border = BorderStroke(1.dp, PhosphorGreen.copy(alpha = if (pressed) 0.95f else 0.52f)),
        modifier = Modifier
            .minimumInteractiveComponentSize()
            .widthIn(min = 56.dp)
            .height(48.dp)
            .testTag(testTag)
    ) {
        Box(
            contentAlignment = Alignment.Center,
            modifier = Modifier.padding(horizontal = 10.dp)
        ) {
            Text(
                text = label,
                style = MaterialTheme.typography.titleSmall,
                color = if (pressed) PhosphorGreen else Color(0xFFD2FFCD)
            )
        }
    }
}
