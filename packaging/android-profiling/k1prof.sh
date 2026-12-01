#!/system/bin/sh
# Runs ON THE TABLET as root. Profiles OpenJKDF2 with simpleperf.
#   sh /data/local/tmp/k1prof.sh [seconds] [delay]
# seconds: how long to record (default 20)
# delay:   seconds to wait before recording, so you can switch to the game
#          when running this from a terminal app on the tablet (default 0)
SECS=${1:-20}
DELAY=${2:-0}
DIR=/data/local/tmp
OUT=/sdcard/OpenJKDF2-perf-report.txt
PKG=org.openjkdf2.app

if [ "$(id -u)" != "0" ]; then
    echo "Needs root: run it with su -c \"sh $DIR/k1prof.sh\""; exit 1
fi
if [ ! -x "$DIR/simpleperf" ]; then
    echo "simpleperf isn't installed; run the installer first."; exit 1
fi
if [ "$DELAY" -gt 0 ]; then
    echo "Switch to the game now; recording starts in $DELAY s."
    sleep "$DELAY"
fi
PID=$(pidof "$PKG")
if [ -z "$PID" ]; then
    echo "OpenJKDF2 isn't running. Start it and load a level first."; exit 1
fi
echo "Recording $SECS s of OpenJKDF2 (pid $PID)..."
"$DIR/simpleperf" record -p "$PID" --duration "$SECS" -o "$DIR/perf.data" || exit 1
{
    echo "== By function"
    "$DIR/simpleperf" report -i "$DIR/perf.data" --sort dso,symbol
    echo
    echo "== By thread"
    "$DIR/simpleperf" report -i "$DIR/perf.data" --sort comm,tid
} > "$OUT" 2>&1
echo "Done: $OUT"
