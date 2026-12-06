@echo off
rem Clean build of GMSQ1 on Windows (run from a "x64 Native Tools" or normal command prompt).
cd /d "%~dp0"

echo Removing the old build folder...
if exist build rmdir /s /q build

cmake -B build -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1

cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1

echo.
echo Done. Plug-in and app are in build\GMSQ1_artefacts\Release\
