# CMake toolchain file: 32-bit ARMv7-A (armeabi-v7a), Android 7.0 (API 24)
# Target: NVIDIA Shield Tablet K1 (Tegra K1, Cortex-A15, NEON/VFPv4)
set(ANDROID_ABI armeabi-v7a)
set(ANDROID_ARM_NEON TRUE)
# ARM (A32) or Thumb-2 (T32) encoding; override with OPENJKDF2_ARM_MODE=thumb to compare
if(DEFINED ENV{OPENJKDF2_ARM_MODE} AND NOT "$ENV{OPENJKDF2_ARM_MODE}" STREQUAL "")
    set(ANDROID_ARM_MODE $ENV{OPENJKDF2_ARM_MODE})
else()
    set(ANDROID_ARM_MODE arm)
endif()
set(ANDROID_PLATFORM android-24)
set(ANDROID_NDK $ENV{ANDROID_NDK_HOME})

include("$ENV{ANDROID_NDK_HOME}/build/cmake/android.toolchain.cmake")

# Cortex-A15-generation CPU flags for every project built with this toolchain
# (see android_armv7_cpu_flags.cmake for why this isn't done via *_FLAGS_INIT).
set(OPENJKDF2_ARMV7_CPU_FLAGS "-march=armv7ve -mfpu=neon-vfpv4 -mtune=cortex-a15")
set(CMAKE_PROJECT_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/android_armv7_cpu_flags.cmake")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(PLAT_ANDROID_ARMV7 TRUE)
set(ANDROID TRUE)

message( STATUS "Android ARMv7-A (armeabi-v7a, API 24, ${ANDROID_ARM_MODE} mode, ${OPENJKDF2_ARMV7_CPU_FLAGS}) toolchain invoked" )
