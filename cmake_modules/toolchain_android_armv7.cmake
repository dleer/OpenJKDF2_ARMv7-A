# CMake toolchain file: 32-bit ARMv7-A (armeabi-v7a), Android 7.0 (API 24)
# Target: NVIDIA Shield Tablet K1 (Tegra K1, Cortex-A15, NEON/VFPv4)
set(ANDROID_ABI armeabi-v7a)
set(ANDROID_ARM_NEON TRUE)
set(ANDROID_ARM_MODE arm)
set(ANDROID_PLATFORM android-24)
set(ANDROID_NDK $ENV{ANDROID_NDK_HOME})

include("$ENV{ANDROID_NDK_HOME}/build/cmake/android.toolchain.cmake")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(PLAT_ANDROID_ARMV7 TRUE)
set(ANDROID TRUE)

message( STATUS "Android ARMv7-A (armeabi-v7a, API 24) toolchain invoked" )
