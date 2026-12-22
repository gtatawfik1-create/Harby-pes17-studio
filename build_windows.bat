@echo off
rem Usage: build_windows.bat C:\Qt\6.x.x\msvc2022_64   (run from "x64 Native Tools Command Prompt")
if "%~1"=="" (echo Pass your Qt folder, e.g. build_windows.bat C:\Qt\6.8.0\msvc2022_64 & exit /b 1)
cd /d "%~dp0"
cmake -S . -B build -DCMAKE_PREFIX_PATH="%~1" || exit /b 1
cmake --build build --config Release || exit /b 1
set "PATH=%~1\bin;%PATH%"
ctest --test-dir build -C Release --output-on-failure || exit /b 1
if not exist dist mkdir dist
copy /y build\Release\HarbyPES17Studio.exe dist\ >nul || exit /b 1
"%~1\bin\windeployqt.exe" --release dist\HarbyPES17Studio.exe || exit /b 1
echo Done: dist\HarbyPES17Studio.exe
