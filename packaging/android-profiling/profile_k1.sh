#!/bin/sh
# Profiles OpenJKDF2 on the tablet and copies the report here.
#   ./profile_k1.sh [seconds]     (default 20; start a level first)
cd "$(dirname "$0")" || exit 1
SECS=${1:-20}
adb shell "su -c 'sh /data/local/tmp/k1prof.sh $SECS 0'" || exit 1
adb pull /sdcard/OpenJKDF2-perf-report.txt report.txt && echo "Wrote report.txt"
