@echo off
setlocal
cd /d "%~dp0"
if not defined ZIG set "ZIG=zig"
if not exist build mkdir build
"%ZIG%" rc relay.rc build\relay.res
if errorlevel 1 exit /b 1
"%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 -fno-exceptions -fno-rtti -municode -D_UNICODE -Wall -Wextra -Wl,--subsystem,windows -s relay.cpp build\relay.res -luser32 -lshell32 -lole32 -loleaut32 -luuid -lgdi32 -lgdiplus -lcomdlg32 -ldwmapi -lwintrust -lcrypt32 -ladvapi32 -lbcrypt -o build\Relay.exe
if errorlevel 1 exit /b 1
echo Built build\Relay.exe
