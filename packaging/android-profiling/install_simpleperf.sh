#!/bin/sh
# Installs simpleperf and the profiling script on the tablet (over adb).
cd "$(dirname "$0")" || exit 1
command -v adb >/dev/null || { echo "adb not found. Install Android platform-tools and add it to PATH."; exit 1; }
adb wait-for-device
adb push simpleperf /data/local/tmp/simpleperf || exit 1
adb push k1prof.sh /data/local/tmp/k1prof.sh || exit 1
adb shell chmod 755 /data/local/tmp/simpleperf /data/local/tmp/k1prof.sh
adb shell /data/local/tmp/simpleperf --version || exit 1
adb shell "su -c id" | grep -q "uid=0" && echo "Root OK." || echo "Warning: su didn't give root; allow root for 'shell' in your root manager."
echo "Installed. Run ./profile_k1.sh with the game in a level."
