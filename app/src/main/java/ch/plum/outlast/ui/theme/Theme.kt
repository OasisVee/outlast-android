package ch.plum.outlast.ui.theme

import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Shapes
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import ch.plum.outlast.R

val NightBg = Color(0xFF0C120E)
val NightSurface = Color(0xFF131D16)
val NightSurfaceHigh = Color(0xFF1A281F)
val NightSurfaceHighest = Color(0xFF223428)
val PhosphorGreen = Color(0xFF8EFF82)
val PhosphorGreenDim = Color(0xFF4FB84A)
val SageMuted = Color(0xFFA0C3A5)
val TextPrimary = Color(0xFFE1EEE4)
val TextSecondary = Color(0xFF9BB49F)
val BorderGlow = Color(0xFF2D4B34)
val RecRed = Color(0xFFFF5A52)
val AmberWarn = Color(0xFFFFC857)

private val OutlastDarkColorScheme = darkColorScheme(
    primary = PhosphorGreen,
    onPrimary = Color(0xFF072108),
    primaryContainer = Color(0xFF1B3B20),
    onPrimaryContainer = PhosphorGreen,
    secondary = SageMuted,
    onSecondary = Color(0xFF0C1D11),
    secondaryContainer = NightSurfaceHigh,
    onSecondaryContainer = TextPrimary,
    tertiary = AmberWarn,
    onTertiary = Color(0xFF261A00),
    background = NightBg,
    onBackground = TextPrimary,
    surface = NightSurface,
    onSurface = TextPrimary,
    surfaceVariant = NightSurfaceHigh,
    onSurfaceVariant = TextSecondary,
    outline = BorderGlow,
    outlineVariant = Color(0xFF1E3223),
    error = RecRed,
    onError = Color(0xFF330604),
    errorContainer = Color(0xFF471210),
    onErrorContainer = Color(0xFFFFB4AF)
)

val SpaceGroteskFamily = FontFamily(
    Font(R.font.space_grotesk, FontWeight.Normal),
    Font(R.font.space_grotesk, FontWeight.Medium),
    Font(R.font.space_grotesk, FontWeight.Bold)
)

val JetBrainsMonoFamily = FontFamily(
    Font(R.font.jetbrains_mono, FontWeight.Normal),
    Font(R.font.jetbrains_mono, FontWeight.Medium),
    Font(R.font.jetbrains_mono, FontWeight.Bold)
)

val OutlastTypography = Typography(
    displaySmall = TextStyle(
        fontFamily = SpaceGroteskFamily,
        fontWeight = FontWeight.Bold,
        fontSize = 32.sp,
        lineHeight = 38.sp,
        letterSpacing = (-0.5).sp
    ),
    headlineSmall = TextStyle(
        fontFamily = SpaceGroteskFamily,
        fontWeight = FontWeight.Bold,
        fontSize = 22.sp,
        lineHeight = 28.sp
    ),
    titleMedium = TextStyle(
        fontFamily = SpaceGroteskFamily,
        fontWeight = FontWeight.Bold,
        fontSize = 16.sp,
        lineHeight = 22.sp,
        letterSpacing = 0.2.sp
    ),
    titleSmall = TextStyle(
        fontFamily = JetBrainsMonoFamily,
        fontWeight = FontWeight.Bold,
        fontSize = 13.sp,
        lineHeight = 18.sp,
        letterSpacing = 0.6.sp
    ),
    bodyLarge = TextStyle(
        fontFamily = SpaceGroteskFamily,
        fontWeight = FontWeight.Normal,
        fontSize = 15.sp,
        lineHeight = 22.sp
    ),
    bodyMedium = TextStyle(
        fontFamily = SpaceGroteskFamily,
        fontWeight = FontWeight.Normal,
        fontSize = 14.sp,
        lineHeight = 20.sp
    ),
    bodySmall = TextStyle(
        fontFamily = JetBrainsMonoFamily,
        fontWeight = FontWeight.Normal,
        fontSize = 12.sp,
        lineHeight = 17.sp
    ),
    labelLarge = TextStyle(
        fontFamily = SpaceGroteskFamily,
        fontWeight = FontWeight.Bold,
        fontSize = 14.sp,
        lineHeight = 20.sp,
        letterSpacing = 0.3.sp
    ),
    labelSmall = TextStyle(
        fontFamily = JetBrainsMonoFamily,
        fontWeight = FontWeight.Medium,
        fontSize = 11.sp,
        lineHeight = 15.sp,
        letterSpacing = 0.5.sp
    )
)

val OutlastShapes = Shapes(
    small = RoundedCornerShape(8.dp),
    medium = RoundedCornerShape(14.dp),
    large = RoundedCornerShape(20.dp)
)

@Composable
fun OutlastTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = OutlastDarkColorScheme,
        typography = OutlastTypography,
        shapes = OutlastShapes,
        content = content
    )
}
