@echo off
setlocal

cd /d "%~dp0.."
if errorlevel 1 (
    echo Could not enter the darkmod-engine repository root.
    pause
    exit /b 1
)

echo Configuring darkmod-engine for Windows x64 Release...
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 -DWITH_TOOLS=OFF
if errorlevel 1 goto :failed

echo Building darkmod-engine...
cmake --build build/windows --config Release --parallel
if errorlevel 1 goto :failed

if not exist "runtime\darkmod.x64.exe" (
    echo runtime\darkmod.x64.exe was not built.
    goto :failed
)

if /I "%~1"=="--build-only" (
    echo Build complete: runtime\darkmod.x64.exe
    endlocal
    exit /b 0
)

cd runtime
if errorlevel 1 goto :failed

echo Starting darkmod...
.\darkmod.x64.exe
if errorlevel 1 (
    echo darkmod exited with an error code.
    pause
    exit /b 1
)

endlocal
exit /b 0

:failed
echo.
echo The build or launch failed. Read the output above.
pause
exit /b 1
