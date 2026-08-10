@echo off
setlocal

where cl >nul 2>nul
if errorlevel 1 (
    echo [ERROR] Visual Studio C++ Build Tools were not found in PATH.
    echo.
    echo Open "x64 Native Tools Command Prompt for VS" and run build.bat again.
    exit /b 1
)

if not exist build mkdir build

cl /nologo /std:c++17 /O2 /EHsc /DUNICODE /D_UNICODE ^
  src\ShowActionsRing.cpp ^
  /link /SUBSYSTEM:WINDOWS /OUT:build\ShowActionsRing.exe

if errorlevel 1 (
    echo.
    echo Build failed.
    exit /b 1
)

echo.
echo Build complete:
echo   build\ShowActionsRing.exe
