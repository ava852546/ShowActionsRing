@echo off
setlocal
pushd "%~dp0"
if not exist build mkdir build

where cl >nul 2>nul
if not errorlevel 1 goto msvc
if defined ZIG_EXE goto zig
where zig >nul 2>nul
if not errorlevel 1 (
    set "ZIG_EXE=zig"
    goto zig
)
echo [ERROR] Open the x64 Native Tools Command Prompt for Visual Studio,
echo or set ZIG_EXE to the full path of a portable Zig compiler.
popd
exit /b 1

:msvc
cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /DUNICODE /D_UNICODE ^
  /Fobuild\ShowActionsRing.obj src\ShowActionsRing.cpp ^
  /link /SUBSYSTEM:WINDOWS /OUT:build\ShowActionsRing.exe ^
  winhttp.lib iphlpapi.lib ws2_32.lib shell32.lib user32.lib
goto result

:zig
"%ZIG_EXE%" c++ -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE ^
  -municode -Wl,--subsystem,windows src\ShowActionsRing.cpp ^
  -lwinhttp -liphlpapi -lws2_32 -lshell32 -o build\ShowActionsRing.exe

:result
if errorlevel 1 (
    echo Build failed.
    popd
    exit /b 1
)
echo Build complete: build\ShowActionsRing.exe
popd
exit /b 0
