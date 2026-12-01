#!/bin/sh
# Profile OpenJKDF2 on a rooted Android device with simpleperf (CPU sampling).
# Usage, from the folder holding this script and the simpleperf binary:
#   1. Start the game and load a level; stand somewhere typical.
#   2. ./profile_k1.sh [seconds]      (default 20)
#   3. Send report.txt.
set -e
SECONDS_TO_RECORD=${1:-20}
PKG=org.openjkdf2.app
DIR=/data/local/tmp

adb push simpleperf "$DIR/simpleperf" >/dev/null
adb shell chmod 755 "$DIR/simpleperf"

PID=$(adb shell pidof "$PKG" | tr -d '\r')
if [ -z "$PID" ]; then
    echo "OpenJKDF2 isn't running. Start the game and load a level first." >&2
    exit 1
fi

echo "Recording $SECONDS_TO_RECORD s of PID $PID..."
adb shell su -c "'$DIR/simpleperf record -p $PID --duration $SECONDS_TO_RECORD -o $DIR/perf.data'"
adb shell su -c "'$DIR/simpleperf report -i $DIR/perf.data --sort dso,symbol'" > report.txt
adb shell su -c "'$DIR/simpleperf report -i $DIR/perf.data --sort comm,tid'" >> report.txt
echo "Wrote report.txt"
