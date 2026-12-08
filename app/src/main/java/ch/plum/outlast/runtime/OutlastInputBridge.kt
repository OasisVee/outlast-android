package ch.plum.outlast.runtime

import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent

/**
 * SDL2 scancodes matching Outlast's default Linux keyboard bindings and native runtime input bridge.
 */
object OutlastInputBridge {
    const val SC_W = 26
    const val SC_A = 4
    const val SC_S = 22
    const val SC_D = 7
    const val SC_E = 8
    const val SC_F = 9
    const val SC_R = 21
    const val SC_SPACE = 44
    const val SC_LSHIFT = 225
    const val SC_LCTRL = 224
    const val SC_ESC = 41
    const val MOUSE_RIGHT = 3

    val hasNativeRuntime: Boolean by lazy {
        try {
            System.loadLibrary("SDL2")
            System.loadLibrary("main")
            true
        } catch (_: UnsatisfiedLinkError) {
            false
        }
    }

    @JvmStatic
    private external fun nativeInjectKey(scancode: Int, down: Boolean)

    @JvmStatic
    private external fun nativeInjectMouseRel(dx: Int, dy: Int)

    @JvmStatic
    private external fun nativeInjectMouseButton(button: Int, down: Boolean)

    fun sendKey(scancode: Int, down: Boolean) {
        if (!hasNativeRuntime) return
        try {
            nativeInjectKey(scancode, down)
        } catch (_: Throwable) {
        }
    }

    fun sendMouseRel(dx: Int, dy: Int) {
        if (!hasNativeRuntime) return
        try {
            nativeInjectMouseRel(dx, dy)
        } catch (_: Throwable) {
        }
    }

    fun sendMouseButton(button: Int, down: Boolean) {
        if (!hasNativeRuntime) return
        try {
            nativeInjectMouseButton(button, down)
        } catch (_: Throwable) {
        }
    }

    fun isControllerKeyEvent(event: KeyEvent): Boolean {
        val kc = event.keyCode
        if (kc == KeyEvent.KEYCODE_VOLUME_UP ||
            kc == KeyEvent.KEYCODE_VOLUME_DOWN ||
            kc == KeyEvent.KEYCODE_VOLUME_MUTE ||
            kc == KeyEvent.KEYCODE_POWER
        ) {
            return false
        }
        if (KeyEvent.isGamepadButton(kc)) return true
        val src = event.source
        if ((src and (InputDevice.SOURCE_GAMEPAD or InputDevice.SOURCE_JOYSTICK)) != 0) return true
        if ((src and InputDevice.SOURCE_DPAD) != 0 && (
                kc == KeyEvent.KEYCODE_DPAD_UP ||
                    kc == KeyEvent.KEYCODE_DPAD_DOWN ||
                    kc == KeyEvent.KEYCODE_DPAD_LEFT ||
                    kc == KeyEvent.KEYCODE_DPAD_RIGHT ||
                    kc == KeyEvent.KEYCODE_DPAD_CENTER
                )
        ) {
            return true
        }
        return false
    }

    fun hasActiveJoystickAxis(event: MotionEvent): Boolean {
        val deadzone = 0.25f
        return kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_X)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_Y)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_Z)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_RZ)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_LTRIGGER)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_RTRIGGER)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_BRAKE)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_GAS)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_HAT_X)) > deadzone ||
            kotlin.math.abs(event.getAxisValue(MotionEvent.AXIS_HAT_Y)) > deadzone
    }
}
