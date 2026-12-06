@echo off
rem Builds dist\GMSQ1-<version>-Windows-Setup.exe with Inno Setup (https://jrsoftware.org/isdl.php).
rem Run build.bat first.
cd /d "%~dp0"

set ISCC="%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist %ISCC% set ISCC="%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not exist %ISCC% (
    echo Inno Setup 6 was not found. Install it from https://jrsoftware.org/isdl.php
    exit /b 1
)

if not exist "..\..\build\GMSQ1_artefacts\Release\VST3\GMSQ1.vst3" (
    echo Build first: run build.bat
    exit /b 1
)

%ISCC% GMSQ1.iss
if errorlevel 1 exit /b 1

echo.
echo Done. The installer is in the dist folder.
