#!/bin/bash
# Fetch ANGLE for Android arm64 into the launcher's jniLibs, so the game
# carries its own ANGLE (libEGL_angle.so + libGLESv2_angle.so) for devices
# that ship none built in.
#
# What this does and does not do — read before expecting a miracle:
# the game renders through SDL_GPU, whose drivers in this SDL are Vulkan
# only; ANGLE is an OpenGL ES implementation, and no GL context is created
# today. Pointing SDL's GL loader (and the system EGL stub) at the bundled
# ANGLE — LauncherActivity does this when the libraries load — therefore
# changes nothing for the Vulkan GPU device: on a device with no Vulkan at
# all the game still stops with its "needs Vulkan" dialog. Bundled ANGLE
# pays off the day a GLES presenter exists (see docs/android-port-plan.md),
# and for any GL use until then. What it never does is smuggle a Vulkan
# driver in: Android's Vulkan loader ignores per-app ICDs
# (VK_ICD_FILENAMES has no effect there), by design.
#
# Source: the official Chromium CIPD package angle/android-arm64 (BSD-style
# licensed, redistributable). Pin a version with ANGLE_VERSION=<tag or
# instance id>; the default tracks the package's latest.
# The libraries are NOT committed to git (see worms_launcher/.gitignore);
# scripts/build_android.sh refetches them when missing (WORMHEAD_NO_ANGLE=1
# skips that). To inspect or rebuild ANGLE yourself instead:
# https://chromium.googlesource.com/angle/angle — the three .so below are
# all we take from it.
#
# Needs: curl and python3 (for the unzip). llvm-strip runs on the installed
# copies when the NDK is found, as build_android.sh does for libwormhead.so.
set -euo pipefail

cd "$(dirname "$0")/.."

VERSION="${ANGLE_VERSION:-latest}"
JNILIBS="worms_launcher/app/src/main/jniLibs/arm64-v8a"
URL="https://chrome-infra-packages.appspot.com/dl/angle/android-arm64/${VERSION}"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

echo "fetching angle/android-arm64 ($VERSION) ..."
if ! curl -fL --max-time 300 -o "$TMP/angle.zip" "$URL"; then
    echo "error: cannot download $URL" >&2
    echo "       check the network, or place libEGL_angle.so and" >&2
    echo "       libGLESv2_angle.so (arm64-v8a) into $JNILIBS/ by hand" >&2
    exit 1
fi

if ! python3 -m zipfile -e "$TMP/angle.zip" "$TMP/pkg"; then
    echo "error: the download is not a zip (CIPD layout changed?)" >&2
    exit 1
fi

mkdir -p "$JNILIBS"
missing=""
for lib in libEGL_angle.so libGLESv2_angle.so libGLESv1_CM_angle.so; do
    found=$(find "$TMP/pkg" -name "$lib" | head -n 1)
    if [ -z "$found" ]; then
        missing="$missing $lib"
        continue
    fi
    cp "$found" "$JNILIBS/$lib"
    echo "installed $JNILIBS/$lib ($(wc -c < "$JNILIBS/$lib") bytes)"
done

# The EGL+GLESv2 pair is what SDL's GL loader loads; without it the fetch
# brought nothing usable. GLESv1_CM is ANGLE's companion library and the
# package normally ships it too — its absence only loses GLESv1 contexts.
if [ ! -f "$JNILIBS/libEGL_angle.so" ] || [ ! -f "$JNILIBS/libGLESv2_angle.so" ]; then
    echo "error: the package contained no usable EGL/GLESv2 pair; missing:$missing" >&2
    echo "       contents were:" >&2
    find "$TMP/pkg" -type f | head -n 20 >&2
    exit 1
fi
if [ -n "$missing" ]; then
    echo "warning: absent from the package:$missing" >&2
fi

NDK="${ANDROID_NDK_HOME:-}"
if [ -z "$NDK" ] && [ -n "${ANDROID_SDK_HOME:-}" ]; then
    NDK=$(find "$ANDROID_SDK_HOME/ndk" -maxdepth 1 -mindepth 1 -type d 2>/dev/null | sort | tail -n 1)
fi
if [ -n "$NDK" ]; then
    STRIP=$(find "$NDK" -name llvm-strip -path "*aarch64-linux-android*" | head -n 1)
    if [ -n "$STRIP" ]; then
        for lib in "$JNILIBS"/lib*_angle.so; do
            "$STRIP" "$lib"
        done
        echo "stripped with $STRIP"
    fi
fi

echo "ANGLE $VERSION installed into $JNILIBS:"
sha256sum "$JNILIBS"/lib*_angle.so
echo "note: kept out of git on purpose; build_android.sh refetches when missing."
