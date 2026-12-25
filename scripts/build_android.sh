#!/bin/bash
# Build the Android APK in one command: the engine with waf against the
# NDK (r30 known to work), its library into the launcher's jniLibs, the
# pages and fonts into its assets, then gradle.
#
# Usage: scripts/build_android.sh [api]      (api the engine is built for,
#                                             26 by default; keep it equal
#                                             to minSdk in the launcher)
# Needs: ANDROID_NDK_HOME (or ANDROID_SDK_HOME with an ndk/ inside) for
# ./waf configure --android, and a JDK for gradle. A signing keystore for
# a release build goes through gradle's own options, not this script.
set -euo pipefail

cd "$(dirname "$0")/.."

API="${1:-26}"
LAUNCHER=worms_launcher
JNILIBS="$LAUNCHER/app/src/main/jniLibs/arm64-v8a"
ASSETS="$LAUNCHER/app/src/main/assets"

./waf configure --android=aarch64,clang,"$API"
./waf build

SO=$(find build -name libwormhead.so | head -n 1)
if [ -z "$SO" ]; then
    echo "libwormhead.so was not built" >&2
    exit 1
fi

mkdir -p "$JNILIBS"
cp "$SO" "$JNILIBS/libwormhead.so"

# Strip the copy the APK ships, where the NDK's strip is at hand.
NDK="${ANDROID_NDK_HOME:-}"
if [ -z "$NDK" ] && [ -n "${ANDROID_SDK_HOME:-}" ]; then
    NDK=$(find "$ANDROID_SDK_HOME/ndk" -maxdepth 1 -mindepth 1 -type d 2>/dev/null | sort | tail -n 1)
fi
if [ -n "$NDK" ]; then
    STRIP=$(find "$NDK" -name llvm-strip -path "*aarch64-linux-android*" | head -n 1)
    if [ -n "$STRIP" ]; then
        "$STRIP" "$JNILIBS/libwormhead.so"
    fi
fi

# The pages and fonts the game reads from its assets: the app's own,
# refreshed whole so no page the build has lost its way back.
mkdir -p "$ASSETS/pages" "$ASSETS/fonts"
cp -a code/app/core/pages/. "$ASSETS/pages/"
cp -a code/app/rmlui/pages/. "$ASSETS/pages/"
cp -a code/app/core/fonts/. "$ASSETS/fonts/"

# ANGLE beside the game for devices with none built in (scripts/fetch_angle.sh):
# fetched only when missing, and never fatal — without it the device's own
# drivers carry the GL layer. WORMHEAD_NO_ANGLE=1 skips the fetch entirely.
if [ -z "${WORMHEAD_NO_ANGLE:-}" ] && [ ! -f "$JNILIBS/libEGL_angle.so" ]; then
    scripts/fetch_angle.sh || echo "warning: ANGLE not fetched; continuing with device drivers only" >&2
fi

if [ ! -f "$LAUNCHER/app/build.gradle" ]; then
    echo "$LAUNCHER/app/build.gradle is missing; gradle cannot build the app" >&2
    exit 1
fi

(cd "$LAUNCHER" && ./gradlew :app:assembleDebug)

echo "APK: $LAUNCHER/app/build/outputs/apk/debug/app-debug.apk"
