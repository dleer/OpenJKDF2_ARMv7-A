@echo off
rem Installs simpleperf and the profiling script on the tablet (over adb).
cd /d "%~dp0"
where adb >nul 2>nul || (echo adb not found. Install Android platform-tools and add it to PATH. & pause & exit /b 1)
adb wait-for-device
adb push simpleperf /data/local/tmp/simpleperf || goto fail
adb push k1prof.sh /data/local/tmp/k1prof.sh || goto fail
adb shell chmod 755 /data/local/tmp/simpleperf /data/local/tmp/k1prof.sh
adb shell /data/local/tmp/simpleperf --version || goto fail
adb shell "su -c id" | find "uid=0" >nul && (echo Root OK.) || (echo Warning: su did not give root; allow root for shell in your root manager.)
echo Installed. Run profile_k1.bat with the game in a level.
pause
exit /b 0
:fail
echo Install failed.
pause
exit /b 1
