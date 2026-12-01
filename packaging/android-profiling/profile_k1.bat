@echo off
rem Profiles OpenJKDF2 on the tablet and copies the report here.
rem   profile_k1.bat [seconds]   (default 20; start a level first)
cd /d "%~dp0"
set SECS=%1
if "%SECS%"=="" set SECS=20
adb shell "su -c 'sh /data/local/tmp/k1prof.sh %SECS% 0'" || goto fail
adb pull /sdcard/OpenJKDF2-perf-report.txt report.txt || goto fail
echo Wrote report.txt
pause
exit /b 0
:fail
pause
exit /b 1
