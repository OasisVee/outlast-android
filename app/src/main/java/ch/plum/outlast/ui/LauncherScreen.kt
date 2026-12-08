package ch.plum.outlast.ui

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.FolderOpen
import androidx.compose.material.icons.rounded.Gamepad
import androidx.compose.material.icons.rounded.Memory
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Storage
import androidx.compose.material.icons.rounded.Tune
import androidx.compose.material.icons.rounded.Videocam
import androidx.compose.material.icons.rounded.WarningAmber
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CheckboxDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.RadioButton
import androidx.compose.material3.RadioButtonDefaults
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.minimumInteractiveComponentSize
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import ch.plum.outlast.BuildConfig
import ch.plum.outlast.R
import ch.plum.outlast.data.ResolutionPreset
import ch.plum.outlast.ui.theme.AmberWarn
import ch.plum.outlast.ui.theme.BorderGlow
import ch.plum.outlast.ui.theme.NightBg
import ch.plum.outlast.ui.theme.NightSurface
import ch.plum.outlast.ui.theme.NightSurfaceHigh
import ch.plum.outlast.ui.theme.PhosphorGreen
import ch.plum.outlast.ui.theme.RecRed

@Composable
fun LauncherScreen(
    uiState: LauncherUiState,
    onSelectResolution: (ResolutionPreset) -> Unit,
    onSkipMoviesChanged: (Boolean) -> Unit,
    onTouchOverlayChanged: (Boolean) -> Unit,
    onImportUriSelected: (android.net.Uri) -> Unit,
    onCancelImport: () -> Unit,
    onLaunchSession: () -> Unit
) {
    val folderPickerLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.OpenDocumentTree()
    ) { uri ->
        if (uri != null) {
            onImportUriSelected(uri)
        }
    }

    Scaffold(
        containerColor = NightBg,
        contentWindowInsets = WindowInsets.safeDrawing
    ) { innerPadding ->
        BoxWithConstraints(
            modifier = Modifier
                .fillMaxSize()
                .background(
                    Brush.verticalGradient(
                        colors = listOf(Color(0xFF0A120C), NightBg, Color(0xFF080D0A))
                    )
                )
                .padding(innerPadding)
        ) {
            val isWide = maxWidth >= 720.dp
            val scrollState = rememberScrollState()

            Column(
                modifier = Modifier
                    .fillMaxSize()
                    .verticalScroll(scrollState)
                    .padding(horizontal = 20.dp, vertical = 16.dp),
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .widthIn(max = 1040.dp),
                    verticalArrangement = Arrangement.spacedBy(16.dp)
                ) {
                    HeroHeaderCard(isDataReady = uiState.isDataReady)

                    if (isWide) {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.spacedBy(16.dp),
                            verticalAlignment = Alignment.Top
                        ) {
                            Column(
                                modifier = Modifier.weight(1f),
                                verticalArrangement = Arrangement.spacedBy(16.dp)
                            ) {
                                StatusAndActionsCard(
                                    uiState = uiState,
                                    onImportClick = {
                                        if (uiState.isImporting) onCancelImport()
                                        else folderPickerLauncher.launch(null)
                                    },
                                    onLaunchClick = onLaunchSession
                                )
                                StorageAndControlsCard(uiState = uiState)
                            }
                            Column(
                                modifier = Modifier.weight(1f),
                                verticalArrangement = Arrangement.spacedBy(16.dp)
                            ) {
                                ResolutionSelectorCard(
                                    selected = uiState.config.resolution,
                                    onSelect = onSelectResolution
                                )
                                LaunchOptionsCard(
                                    skipMovies = uiState.config.skipMovies,
                                    touchOverlay = uiState.config.touchOverlay,
                                    onSkipMoviesChanged = onSkipMoviesChanged,
                                    onTouchOverlayChanged = onTouchOverlayChanged
                                )
                            }
                        }
                    } else {
                        StatusAndActionsCard(
                            uiState = uiState,
                            onImportClick = {
                                if (uiState.isImporting) onCancelImport()
                                else folderPickerLauncher.launch(null)
                            },
                            onLaunchClick = onLaunchSession
                        )
                        ResolutionSelectorCard(
                            selected = uiState.config.resolution,
                            onSelect = onSelectResolution
                        )
                        LaunchOptionsCard(
                            skipMovies = uiState.config.skipMovies,
                            touchOverlay = uiState.config.touchOverlay,
                            onSkipMoviesChanged = onSkipMoviesChanged,
                            onTouchOverlayChanged = onTouchOverlayChanged
                        )
                        StorageAndControlsCard(uiState = uiState)
                    }
                }
            }
        }
    }
}

@Composable
private fun HeroHeaderCard(isDataReady: Boolean) {
    Card(
        modifier = Modifier
            .fillMaxWidth()
            .height(176.dp),
        shape = MaterialTheme.shapes.large,
        border = BorderStroke(1.dp, BorderGlow),
        colors = CardDefaults.cardColors(containerColor = NightSurface)
    ) {
        Box(modifier = Modifier.fillMaxSize()) {
            Image(
                painter = painterResource(id = R.drawable.img_nightvision_banner_1796688841716),
                contentDescription = stringResource(R.string.banner_content_desc),
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxSize()
            )
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(
                        Brush.horizontalGradient(
                            colors = listOf(
                                Color(0xEC0A120C),
                                Color(0xBD0D1810),
                                Color(0x660A120C)
                            )
                        )
                    )
            )
            ViewfinderCornerBrackets(
                color = PhosphorGreen.copy(alpha = 0.45f),
                modifier = Modifier
                    .fillMaxSize()
                    .padding(12.dp)
            )
            Column(
                modifier = Modifier
                    .fillMaxSize()
                    .padding(20.dp),
                verticalArrangement = Arrangement.SpaceBetween
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Surface(
                        color = NightBg.copy(alpha = 0.78f),
                        shape = RoundedCornerShape(6.dp),
                        border = BorderStroke(1.dp, BorderGlow)
                    ) {
                        Row(
                            modifier = Modifier.padding(horizontal = 8.dp, vertical = 4.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(6.dp)
                        ) {
                            Icon(
                                imageVector = Icons.Rounded.Videocam,
                                contentDescription = null,
                                tint = PhosphorGreen,
                                modifier = Modifier.size(14.dp)
                            )
                            Text(
                                text = stringResource(R.string.badge_byog),
                                style = MaterialTheme.typography.labelSmall,
                                color = PhosphorGreen
                            )
                        }
                    }

                    Surface(
                        color = (if (isDataReady) PhosphorGreen else AmberWarn).copy(alpha = 0.16f),
                        shape = RoundedCornerShape(6.dp),
                        border = BorderStroke(
                            1.dp,
                            (if (isDataReady) PhosphorGreen else AmberWarn).copy(alpha = 0.6f)
                        )
                    ) {
                        Text(
                            text = stringResource(
                                if (isDataReady) R.string.badge_ready else R.string.badge_missing
                            ),
                            style = MaterialTheme.typography.labelSmall,
                            color = if (isDataReady) PhosphorGreen else AmberWarn,
                            modifier = Modifier.padding(horizontal = 8.dp, vertical = 4.dp)
                        )
                    }
                }

                Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    Text(
                        text = stringResource(R.string.app_name),
                        style = MaterialTheme.typography.displaySmall,
                        color = PhosphorGreen
                    )
                    Text(
                        text = stringResource(R.string.launcher_subtitle, BuildConfig.VERSION_NAME),
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.secondary
                    )
                }
            }
        }
    }
}

@Composable
private fun StatusAndActionsCard(
    uiState: LauncherUiState,
    onImportClick: () -> Unit,
    onLaunchClick: () -> Unit
) {
    Card(
        modifier = Modifier.fillMaxWidth(),
        shape = MaterialTheme.shapes.medium,
        border = BorderStroke(1.dp, BorderGlow),
        colors = CardDefaults.cardColors(containerColor = NightSurface)
    ) {
        Column(
            modifier = Modifier.padding(18.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Row(
                verticalAlignment = Alignment.Top,
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Icon(
                    imageVector = if (uiState.isDataReady) {
                        Icons.Rounded.CheckCircle
                    } else {
                        Icons.Rounded.WarningAmber
                    },
                    contentDescription = null,
                    tint = if (uiState.isDataReady) PhosphorGreen else AmberWarn,
                    modifier = Modifier
                        .padding(top = 2.dp)
                        .size(20.dp)
                )
                Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    Text(
                        text = uiState.statusMessage,
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.onSurface
                    )
                    uiState.peSummary?.let { pe ->
                        Text(
                            text = stringResource(
                                R.string.session_pe_verified,
                                pe.entryPointHex,
                                pe.sectionCount
                            ),
                            style = MaterialTheme.typography.bodySmall,
                            color = PhosphorGreen
                        )
                    }
                }
            }

            AnimatedVisibility(visible = uiState.isImporting) {
                val fraction = uiState.importProgress?.fraction ?: 0f
                Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    LinearProgressIndicator(
                        progress = { fraction },
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(8.dp)
                            .clip(RoundedCornerShape(4.dp)),
                        color = PhosphorGreen,
                        trackColor = NightSurfaceHigh
                    )
                }
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Button(
                    onClick = onLaunchClick,
                    enabled = uiState.isDataReady && !uiState.isImporting,
                    modifier = Modifier
                        .weight(1f)
                        .minimumInteractiveComponentSize()
                        .testTag("play_button"),
                    shape = MaterialTheme.shapes.small,
                    colors = ButtonDefaults.buttonColors(
                        containerColor = PhosphorGreen,
                        contentColor = MaterialTheme.colorScheme.onPrimary,
                        disabledContainerColor = NightSurfaceHigh,
                        disabledContentColor = MaterialTheme.colorScheme.onSurfaceVariant
                    )
                ) {
                    Icon(
                        imageVector = Icons.Rounded.PlayArrow,
                        contentDescription = null,
                        modifier = Modifier.size(18.dp)
                    )
                    Spacer(Modifier.width(6.dp))
                    Text(
                        text = stringResource(R.string.btn_play),
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                }

                OutlinedButton(
                    onClick = onImportClick,
                    modifier = Modifier
                        .weight(1f)
                        .minimumInteractiveComponentSize()
                        .testTag("import_button"),
                    shape = MaterialTheme.shapes.small,
                    border = BorderStroke(
                        1.dp,
                        if (uiState.isImporting) RecRed else BorderGlow
                    ),
                    colors = ButtonDefaults.outlinedButtonColors(
                        contentColor = if (uiState.isImporting) RecRed else PhosphorGreen
                    )
                ) {
                    Icon(
                        imageVector = if (uiState.isImporting) {
                            Icons.Rounded.Close
                        } else {
                            Icons.Rounded.FolderOpen
                        },
                        contentDescription = null,
                        modifier = Modifier.size(18.dp)
                    )
                    Spacer(Modifier.width(6.dp))
                    Text(
                        text = stringResource(
                            if (uiState.isImporting) R.string.btn_cancel else R.string.btn_import
                        ),
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                }
            }

            if (!uiState.isDataReady && !uiState.isImporting) {
                OutlinedButton(
                    onClick = onLaunchClick,
                    modifier = Modifier
                        .fillMaxWidth()
                        .minimumInteractiveComponentSize()
                        .testTag("inspect_session_button"),
                    shape = MaterialTheme.shapes.small,
                    border = BorderStroke(1.dp, BorderGlow),
                    colors = ButtonDefaults.outlinedButtonColors(
                        contentColor = MaterialTheme.colorScheme.secondary
                    )
                ) {
                    Icon(
                        imageVector = Icons.Rounded.Memory,
                        contentDescription = null,
                        modifier = Modifier.size(18.dp)
                    )
                    Spacer(Modifier.width(8.dp))
                    Text(text = stringResource(R.string.btn_preview_controls))
                }
            }
        }
    }
}

@Composable
private fun ResolutionSelectorCard(
    selected: ResolutionPreset,
    onSelect: (ResolutionPreset) -> Unit
) {
    Card(
        modifier = Modifier.fillMaxWidth(),
        shape = MaterialTheme.shapes.medium,
        border = BorderStroke(1.dp, BorderGlow),
        colors = CardDefaults.cardColors(containerColor = NightSurface)
    ) {
        Column(
            modifier = Modifier.padding(18.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            SectionTitle(
                icon = Icons.Rounded.Tune,
                text = stringResource(R.string.section_graphics)
            )
            val presets = listOf(
                Triple(
                    ResolutionPreset.PERFORMANCE,
                    stringResource(R.string.res_perf_title),
                    stringResource(R.string.res_perf_desc)
                ),
                Triple(
                    ResolutionPreset.STANDARD,
                    stringResource(R.string.res_std_title),
                    stringResource(R.string.res_std_desc)
                ),
                Triple(
                    ResolutionPreset.HIGH,
                    stringResource(R.string.res_high_title),
                    stringResource(R.string.res_high_desc)
                )
            )
            presets.forEach { (preset, title, desc) ->
                val isSelected = selected == preset
                Surface(
                    shape = MaterialTheme.shapes.small,
                    color = if (isSelected) NightSurfaceHigh else Color.Transparent,
                    border = if (isSelected) BorderStroke(1.dp, PhosphorGreen.copy(alpha = 0.5f)) else null,
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(MaterialTheme.shapes.small)
                        .clickable { onSelect(preset) }
                        .minimumInteractiveComponentSize()
                        .testTag("resolution_option_${preset.modeIndex}")
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 10.dp, vertical = 10.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        RadioButton(
                            selected = isSelected,
                            onClick = null,
                            colors = RadioButtonDefaults.colors(
                                selectedColor = PhosphorGreen,
                                unselectedColor = MaterialTheme.colorScheme.onSurfaceVariant
                            )
                        )
                        Column {
                            Text(
                                text = title,
                                style = MaterialTheme.typography.titleMedium,
                                color = if (isSelected) PhosphorGreen else MaterialTheme.colorScheme.onSurface
                            )
                            Text(
                                text = desc,
                                style = MaterialTheme.typography.bodySmall,
                                color = MaterialTheme.colorScheme.onSurfaceVariant
                            )
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun LaunchOptionsCard(
    skipMovies: Boolean,
    touchOverlay: Boolean,
    onSkipMoviesChanged: (Boolean) -> Unit,
    onTouchOverlayChanged: (Boolean) -> Unit
) {
    Card(
        modifier = Modifier.fillMaxWidth(),
        shape = MaterialTheme.shapes.medium,
        border = BorderStroke(1.dp, BorderGlow),
        colors = CardDefaults.cardColors(containerColor = NightSurface)
    ) {
        Column(
            modifier = Modifier.padding(18.dp),
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            SectionTitle(
                icon = Icons.Rounded.Gamepad,
                text = stringResource(R.string.section_options)
            )
            OptionCheckboxRow(
                label = stringResource(R.string.opt_skip_movies),
                checked = skipMovies,
                onCheckedChange = onSkipMoviesChanged,
                testTag = "opt_skip_movies_checkbox"
            )
            HorizontalDivider(color = BorderGlow.copy(alpha = 0.5f))
            OptionCheckboxRow(
                label = stringResource(R.string.opt_touch_controls),
                checked = touchOverlay,
                onCheckedChange = onTouchOverlayChanged,
                testTag = "opt_touch_overlay_checkbox"
            )
        }
    }
}

@Composable
private fun OptionCheckboxRow(
    label: String,
    checked: Boolean,
    onCheckedChange: (Boolean) -> Unit,
    testTag: String
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clip(MaterialTheme.shapes.small)
            .clickable { onCheckedChange(!checked) }
            .minimumInteractiveComponentSize()
            .padding(horizontal = 4.dp, vertical = 6.dp)
            .testTag(testTag),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        Checkbox(
            checked = checked,
            onCheckedChange = null,
            colors = CheckboxDefaults.colors(
                checkedColor = PhosphorGreen,
                uncheckedColor = MaterialTheme.colorScheme.onSurfaceVariant,
                checkmarkColor = MaterialTheme.colorScheme.onPrimary
            )
        )
        Text(
            text = label,
            style = MaterialTheme.typography.bodyLarge,
            color = MaterialTheme.colorScheme.onSurface
        )
    }
}

@Composable
private fun StorageAndControlsCard(uiState: LauncherUiState) {
    Card(
        modifier = Modifier.fillMaxWidth(),
        shape = MaterialTheme.shapes.medium,
        border = BorderStroke(1.dp, BorderGlow),
        colors = CardDefaults.cardColors(containerColor = NightSurface)
    ) {
        Column(
            modifier = Modifier.padding(18.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            SectionTitle(
                icon = Icons.Rounded.Storage,
                text = stringResource(R.string.section_paths)
            )
            Text(
                text = stringResource(R.string.hint_path, uiState.importPath),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
            Text(
                text = stringResource(R.string.hint_user_path, uiState.userPath),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
            HorizontalDivider(
                modifier = Modifier.padding(vertical = 4.dp),
                color = BorderGlow.copy(alpha = 0.5f)
            )
            Text(
                text = stringResource(R.string.hint_controls),
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.secondary
            )
        }
    }
}

@Composable
private fun SectionTitle(
    icon: androidx.compose.ui.graphics.vector.ImageVector,
    text: String
) {
    Row(
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(8.dp),
        modifier = Modifier.padding(bottom = 4.dp)
    ) {
        Icon(
            imageVector = icon,
            contentDescription = null,
            tint = PhosphorGreen,
            modifier = Modifier.size(18.dp)
        )
        Text(
            text = text,
            style = MaterialTheme.typography.titleSmall,
            color = PhosphorGreen
        )
    }
}

@Composable
private fun ViewfinderCornerBrackets(
    color: Color,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier) {
        val len = 18.dp.toPx()
        val stroke = 2.dp.toPx()
        val w = size.width
        val h = size.height
        // Top-left
        drawLine(color, Offset(0f, 0f), Offset(len, 0f), stroke, StrokeCap.Square)
        drawLine(color, Offset(0f, 0f), Offset(0f, len), stroke, StrokeCap.Square)
        // Top-right
        drawLine(color, Offset(w, 0f), Offset(w - len, 0f), stroke, StrokeCap.Square)
        drawLine(color, Offset(w, 0f), Offset(w, len), stroke, StrokeCap.Square)
        // Bottom-left
        drawLine(color, Offset(0f, h), Offset(len, h), stroke, StrokeCap.Square)
        drawLine(color, Offset(0f, h), Offset(0f, h - len), stroke, StrokeCap.Square)
        // Bottom-right
        drawLine(color, Offset(w, h), Offset(w - len, h), stroke, StrokeCap.Square)
        drawLine(color, Offset(w, h), Offset(w, h - len), stroke, StrokeCap.Square)
    }
}
