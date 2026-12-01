# Included after every project() call by toolchain_android_armv7.cmake (via
# CMAKE_PROJECT_INCLUDE), so it also applies to SDL, SDL_mixer and OpenAL, which
# are built as separate projects with the same toolchain.
#
# Compile options come after the NDK's own -march=armv7-a -mfpu=neon on the
# command line, so these take effect (CI checks the resulting ELF attributes).
#
# Cortex-A15-generation code: VFPv4/NEON with fused multiply-add and hardware
# integer divide (armv7ve), scheduled for the A15. VFPv4 and SDIV/UDIV are
# present on every A7/A15/A17 and mandatory in ARMv8's 32-bit mode, so this runs
# on all newer ARM CPUs that run 32-bit code; only pre-A15 cores (A9/A8/A5) are
# excluded.
add_compile_options(-march=armv7ve -mfpu=neon-vfpv4 -mtune=cortex-a15)
