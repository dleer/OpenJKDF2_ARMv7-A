OpenJKDF2 profiling kit (NVIDIA Shield Tablet K1 / ARMv7)

Needs a rooted tablet. Function names come from the game's own libraries.

INSTALL (once, from a computer with adb and USB debugging on)
  Windows:      double-click install_simpleperf.bat
  Mac / Linux:  ./install_simpleperf.sh
  The first time, your root manager may ask to allow root for "shell": allow it.

PROFILE FROM THE COMPUTER
  1. Start OpenJKDF2, load a level, stand somewhere typical.
  2. Windows: profile_k1.bat      Mac / Linux: ./profile_k1.sh
     (optional argument: seconds to record, default 20)
  3. Send report.txt.

PROFILE ON THE TABLET ALONE (after installing once)
  1. Start OpenJKDF2 and load a level.
  2. In a terminal app on the tablet:
       su -c "sh /data/local/tmp/k1prof.sh 20 15"
     (records 20 s after a 15 s delay; switch back to the game during the delay)
  3. Send /sdcard/OpenJKDF2-perf-report.txt.

BUILT-IN PROFILER (no tools needed)
  Setup > Display > Advanced > "Show performance timings" shows CPU and GPU time per
  frame stage on screen and writes it to the log every second (lines starting
  "k1prof:" and "std3D:").
