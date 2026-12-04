#!/usr/bin/env bash
# Reproducible clean-room Lazy JIT Android APK build for Outlast (arm64-v8a).
# Contains ZERO copyrighted game assets; builds Cranelift ARM64 JIT + SDL2 + runtime + APK.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
VERSION="${OL_VERSION:-0.1.0}"
IMAGE="${OL_BUILD_IMAGE:-fc2-build:1}"

echo "==> [1/3] Building Cranelift ARM64 Lazy JIT (liboljit.a)"
docker run --rm -v "$ROOT:/w" -w /w/jit "$IMAGE" \
    cargo build --release --target aarch64-linux-android

echo "==> [2/3] Cross-compiling libmain.so + libSDL2.so (arm64-v8a)"
docker run --rm -v "$ROOT:/w" -w /w "$IMAGE" bash /w/tools/build_android_so.sh

echo "==> [3/3] Assembling signed Android APK"
python3 "$ROOT/tools/make_icon.py"
if [ -z "${OL_KEYSTORE:-}" ]; then
    mkdir -p "$ROOT/work"
    if [ ! -f "$ROOT/work/release.keystore" ]; then
        docker run --rm -v "$ROOT:/w" "$IMAGE" \
            keytool -genkeypair -v -keystore /w/work/release.keystore -storepass android -keypass android \
            -alias outlast -keyalg RSA -keysize 2048 -validity 10000 \
            -dname "CN=OutlastAndroid, O=LocalBuild" >/dev/null 2>&1
    fi
    OL_KEYSTORE="/w/work/release.keystore"
    OL_KEYSTORE_PASSWORD="android"
    OL_KEY_ALIAS="outlast"
    OL_KEY_PASSWORD="android"
fi

docker run --rm -v "$ROOT:/w" -w /w/android \
    -e ANDROID_HOME=/sdk -e ANDROID_SDK_ROOT=/sdk \
    -e OL_KEYSTORE="$OL_KEYSTORE" \
    -e OL_KEYSTORE_PASSWORD="${OL_KEYSTORE_PASSWORD:-}" \
    -e OL_KEY_ALIAS="${OL_KEY_ALIAS:-}" \
    -e OL_KEY_PASSWORD="${OL_KEY_PASSWORD:-}" \
    "$IMAGE" \
    bash -c 'echo "sdk.dir=/sdk" > local.properties && ./gradlew assembleRelease --no-daemon'

mkdir -p "$ROOT/out"
cp "$ROOT/android/app/build/outputs/apk/release/app-release.apk" \
   "$ROOT/out/Outlast-Android-Lazy-${VERSION}.apk"
(cd "$ROOT/out" && sha256sum "Outlast-Android-Lazy-${VERSION}.apk" > SHA256SUMS.txt)
ls -lh "$ROOT/out/Outlast-Android-Lazy-${VERSION}.apk"
cat "$ROOT/out/SHA256SUMS.txt"
