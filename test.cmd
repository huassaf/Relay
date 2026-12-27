@echo off
setlocal
cd /d "%~dp0"
if not defined ZIG set "ZIG=zig"
call build.cmd
if errorlevel 1 exit /b 1
for %%n in (tests layout_tests) do (
  "%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 %%n.cpp -o build\%%n.exe
  if errorlevel 1 exit /b 1
  build\%%n.exe
  if errorlevel 1 exit /b 1
)
start "" /wait build\Relay.exe --self-test
if errorlevel 1 exit /b 1
if exist updates\Relay.relayupdate (
  "%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 -DUNICODE -D_UNICODE verify_update.cpp -lbcrypt -lshell32 -lole32 -luuid -o build\verify.exe
  if errorlevel 1 exit /b 1
  build\verify.exe
  if errorlevel 1 exit /b 1
)
if not exist build\Relay-cleanup-test mkdir build\Relay-cleanup-test
"%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 -DUNICODE -D_UNICODE cleanup_tests.cpp -lbcrypt -lshell32 -lole32 -luuid -o build\Relay-cleanup-test\Relay.exe
if errorlevel 1 exit /b 1
build\Relay-cleanup-test\Relay.exe
if errorlevel 1 exit /b 1
"%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 -DUNICODE -D_UNICODE asset_tests.cpp build\relay.res -luser32 -lshell32 -lole32 -loleaut32 -luuid -lgdi32 -lgdiplus -lcomdlg32 -ldwmapi -lwintrust -lcrypt32 -ladvapi32 -lbcrypt -o build\asset_tests.exe
if errorlevel 1 exit /b 1
build\asset_tests.exe
if errorlevel 1 exit /b 1
"%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 -DUNICODE -D_UNICODE exit_tests.cpp -luser32 -ladvapi32 -lwintrust -lcrypt32 -o build\exit_tests.exe
if errorlevel 1 exit /b 1
build\exit_tests.exe
if errorlevel 1 exit /b 1
if /i "%~1"=="ui" (
  "%ZIG%" c++ -target x86_64-windows-gnu -std=c++17 -O2 -DUNICODE -D_UNICODE ui_tests.cpp build\relay.res -luser32 -lshell32 -lole32 -loleaut32 -luuid -lgdi32 -lgdiplus -lcomdlg32 -ldwmapi -lwintrust -lcrypt32 -ladvapi32 -lbcrypt -o build\ui_tests.exe
  if errorlevel 1 exit /b 1
  build\ui_tests.exe
  if errorlevel 1 exit /b 1
)
echo Tests passed.
