; Inno Setup 6.3 or newer: https://jrsoftware.org/isinfo.php
; Build with installer\windows\make-installer.bat (after build.bat)
; Result: dist\GMSQ1-<version>-Windows-Setup.exe

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif
#define MyAppName   "GMSQ1"
#define MyPublisher "GreyMatters"
#define Artefacts   "..\..\build\GMSQ1_artefacts\Release"

[Setup]
AppId={{29A754F1-909F-4DD3-99C2-193A185F4E78}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyPublisher}
DefaultDirName={autopf}\{#MyPublisher}\{#MyAppName}
DefaultGroupName={#MyPublisher}
DisableProgramGroupPage=yes
OutputDir=..\..\dist
OutputBaseFilename={#MyAppName}-{#MyAppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
UninstallDisplayName={#MyAppName}

[Types]
Name: "full";   Description: "Full installation (VST3 plug-in and standalone app)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plug-in (C:\Program Files\Common Files\VST3)"; Types: full custom
Name: "standalone"; Description: "Standalone application";                             Types: full

[Files]
; a .vst3 is a folder on Windows
Source: "{#Artefacts}\VST3\{#MyAppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#MyAppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\{#MyAppName}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppName}.exe"; Components: standalone
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\{#MyAppName}.exe"; Description: "Start {#MyAppName}"; Flags: nowait postinstall skipifsilent; Components: standalone
