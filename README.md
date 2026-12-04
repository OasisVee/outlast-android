# Outlast for Android (Clean-Room ARM64 Lazy JIT)

Clean-room Android ARM64 (`arm64-v8a`) runtime and launcher for the Linux x86-64 edition of **Outlast** (`OLGame.x86_64`, Unreal Engine 3).

> **Bring Your Own Game (BYOG):** This repository and the built APK contain **zero copyrighted game files, binaries, shaders, or assets**. You must supply your own legal Linux copy of Outlast (`Binaries/Linux/OLGame.x86_64`, `Engine/`, `OLGame/`) via the built-in Storage Access Framework (SAF) importer.

## Highlights

- **Cranelift ARM64 Lazy JIT (`jit/`)**: Compiles x86-64 functions from `OLGame.x86_64` lazily on demand to native AArch64 machine code with an ASLR-safe on-device persistent disk cache (`jit_cache`).
- **Desktop OpenGL 3.2 Core → OpenGL ES 3.2 Bridge (`runtime/src/gl_bridge.c`)**:
  - Real-time `#version 150` → `#version 320 es` GLSL translator (zero shader compile errors across 18,750+ UE3 shaders).
  - Dual-context EGL surfaceless handling (`SharedContext` + `RenderingContext`) synchronized with SDL2 TLS.
  - Zero-copy hardware `GL_TEXTURE_SWIZZLE_R/B` for `GL_BGRA` 2D/3D textures & Color Grading LUTs, `GL_RG8_SNORM` normal-map handling, MRT slot remapping, and O(1) VAO shadow-state guarding for Adreno GPUs.
- **Native Audio, Gamepad & Touch Controls**:
  - Wwise audio callback bridge over SDL2 OpenSL ES (48 kHz 5.1/stereo).
  - Native USB, Bluetooth, and built-in handheld gamepads via SDL2 `GameController` (with corrected non-inverted vertical right-stick look).
  - Optional translucent FPS touch overlay (left virtual stick, right-half drag look, Use/Jump/Crouch/Sprint/Camcorder/Night Vision/Battery/Pause) that automatically hides when gamepad input is detected and reappears on touch.
- **Localized Launcher & SAF Importer (`android/`)**:
  - Automatic English (`res/values/strings.xml`) and German (`res/values-de/strings.xml`) UI, importer progress, and error dialogs following the Android system language.
  - Resolution presets (`1280×720`, `1600×900`, `1920×1080`), skip-startup-movies option, and touch-overlay toggle.

## Verified Hardware Results

Tested on **AYN Odin3** (Snapdragon 8 Elite / Adreno 830, Android 15, OpenGL ES 3.2 `V@0800.72`) at `1280×720`:
- **59–62 FPS** (hitting UE3's 62 FPS frame cap) in-game at Mount Massive Asylum (intro drive, camcorder, night vision, courtyard exploration).
- **0 GLES errors** and **0 shader compile errors**.

| Courtyard (62 FPS) | Night Vision Camcorder (61.6 FPS) |
|---|---|
| ![Asylum Courtyard](docs/images/odin3_asylum_courtyard.jpg) | ![Night Vision](docs/images/odin3_night_vision.jpg) |

## Building

Requires Docker with the Android NDK + Rust (`aarch64-linux-android`) toolchain image (`fc2-build:1`):

```bash
./build.sh
```

Output APK and checksum:
- `out/Outlast-Android-Lazy-0.1.0.apk`
- `out/SHA256SUMS.txt`

## License

MIT — see [LICENSE](LICENSE).
