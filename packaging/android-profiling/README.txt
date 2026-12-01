OpenJKDF2 profiling kit (NVIDIA Shield Tablet K1 / ARMv7)

simpleperf      - Android's CPU sampling profiler (from NDK r27c, 32-bit ARM build)
profile_k1.sh   - runs it over adb and writes report.txt

Needs: adb on the computer, USB debugging on, and a rooted tablet (the game
is a release-style app, so profiling it requires root).

1. Start OpenJKDF2 and load a level. Stand somewhere typical.
2. On the computer, in this folder:   ./profile_k1.sh 20
   (Windows without a shell: run the adb lines from the script by hand.)
3. Send report.txt.

The game also has a built-in profiler: Setup > Display > Advanced >
"Show GPU timings" shows CPU and GPU time per frame stage on screen and
writes it to the log every second (lines starting "k1prof:" and "std3D:").
