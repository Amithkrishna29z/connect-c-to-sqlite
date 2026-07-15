@echo off
setlocal
gcc -O2 -DSQLITE_THREADSAFE=0 main.c sqlite3.c -o "%TEMP%\main_build.exe"
if errorlevel 1 (echo build failed & exit /b 1)
move /y "%TEMP%\main_build.exe" "main.exe" >nul
echo built main.exe
