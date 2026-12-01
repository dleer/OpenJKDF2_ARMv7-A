#!/bin/bash
# Build OpenJKDF2 for 32-bit ARMv7-A Android 7.0+ (armeabi-v7a, API 24),
# e.g. the NVIDIA Shield Tablet K1. Requires ANDROID_NDK_HOME, ANDROID_HOME
# (or ANDROID_SDK_ROOT), JDK 17 and python3 with `cogapp` installed.
#
#   ./build_android_armv7.sh            build the APK
#   ./build_android_armv7.sh install    build, then `adb install` it
set -e

export OPENJKDF2_RELEASE_COMMIT=$(git log -1 --format="%H")
export OPENJKDF2_ABI_LABEL=armv7
export OPENJKDF2_RELEASE_COMMIT_SHORT=$(git rev-parse --short=8 HEAD)
if [ -z "$JAVA_HOME" ] && [ -x /usr/libexec/java_home ]; then
    export JAVA_HOME=$(/usr/libexec/java_home -v 17)
fi

if [ -z "$ANDROID_NDK_HOME" ]; then
    echo "ANDROID_NDK_HOME is not set" >&2
    exit 1
fi

# Prevent macOS headers from getting linked in
unset SDKROOT MACOSX_DEPLOYMENT_TARGET CPLUS_INCLUDE_PATH C_INCLUDE_PATH

ROOT_DIR=$(pwd)
mkdir -p build_android_armv7 && cd build_android_armv7
OPENJKDF2_BUILD_DIR=$(pwd)

cmake .. -DCMAKE_BUILD_TYPE=Release -DPLAT_ANDROID_ARMV7=ON --toolchain "$ROOT_DIR/cmake_modules/toolchain_android_armv7.cmake"
make -j"$(nproc 2>/dev/null || sysctl -n hw.ncpu)" openjkdf2-armv7a

cd "$ROOT_DIR/packaging/android-project"
JNI_DIR=app/src/main/jniLibs/armeabi-v7a
mkdir -p "$JNI_DIR"
cp "$OPENJKDF2_BUILD_DIR/libopenjkdf2-armv7a.so"           "$JNI_DIR/libmain.so"
cp "$OPENJKDF2_BUILD_DIR/openal/lib/libopenal.so"          "$JNI_DIR/libopenal.so" 2>/dev/null || \
cp "$OPENJKDF2_BUILD_DIR/openal/libopenal.so"              "$JNI_DIR/libopenal.so"
cp "$OPENJKDF2_BUILD_DIR/SDL/lib/libSDL3.so"               "$JNI_DIR/libSDL3.so" 2>/dev/null || \
cp "$OPENJKDF2_BUILD_DIR/SDL/libSDL3.so"                   "$JNI_DIR/libSDL3.so"
cp "$OPENJKDF2_BUILD_DIR/SDL_mixer/lib/libSDL3_mixer.so"   "$JNI_DIR/libSDL3_mixer.so" 2>/dev/null || \
cp "$OPENJKDF2_BUILD_DIR/SDL_mixer/libSDL3_mixer.so"       "$JNI_DIR/libSDL3_mixer.so"

./gradlew assembleDebug
cp app/build/outputs/apk/debug/app-debug.apk "$ROOT_DIR/android-OpenJKDF2-armeabi-v7a.apk"
echo "Built $ROOT_DIR/android-OpenJKDF2-armeabi-v7a.apk"

if [ "$1" = "install" ]; then
    adb install -r "$ROOT_DIR/android-OpenJKDF2-armeabi-v7a.apk"
fi
