# Outlast for Android (Kotlin & Jetpack Compose)

Clean-room Android launcher, Storage Access Framework (SAF) game-data importer, and camcorder touch/gamepad runtime console for user-supplied Windows x64 copies of **Outlast** (`Binaries/Win64/OLGame.exe`, `Engine/`, `OLGame/`).

> **Bring Your Own Game (BYOG):** This repository and the built APK contain **zero copyrighted game files, binaries, shaders, or assets**. You must supply your own legal Windows installation of Outlast via the built-in Storage Access Framework (SAF) importer.

## Features

- **Jetpack Compose Launcher (`LauncherScreen`)**:
  - Automatic English (`res/values/strings.xml`) and German (`res/values-de/strings.xml`) localization following the Android system language.
  - Render resolution presets (`1280×720`, `1600×900`, `1920×1080`), skip-startup-movies toggle (`-nostartupmovies`), and touch-overlay toggle persisted in `OutlastPreferences`.
  - Adaptive layout supporting phones, tablets, and handhelds.
- **Resumable SAF Game Importer (`GameImporter`)**:
  - Scans a user-selected directory via `ActivityResultContracts.OpenDocumentTree()` for `Binaries/Win64/OLGame.exe`, `Engine/`, and `OLGame/`.
  - Copies `OLGame.exe` first and verifies Windows PE32+ (`AMD64`, `0x8664`) headers before transferring Win64 binaries and remaining assets.
  - Checks available storage (`StatFs`) with a 300 MB safety margin and resumes cleanly by keeping already-copied matching files.
- **Camcorder Runtime & Input Overlay (`SessionScreen`, `OutlastInputBridge`)**:
  - Translucent FPS touch overlay (left virtual thumbstick mapped to `WASD`, right-half drag look, `BAT`, `NV`, `CAM`, `MENU`, `RUN`, `USE`, `CR`, `JMP`).
  - Automatic overlay hide when physical USB/Bluetooth/built-in gamepad input is detected, fading back in on touchscreen interaction.
  - Safe runtime check for optional native `libSDL2.so` / `libmain.so` libraries with full launch-argument and PE32+ diagnostics when running standalone.

## License

MIT — see [LICENSE](LICENSE).
