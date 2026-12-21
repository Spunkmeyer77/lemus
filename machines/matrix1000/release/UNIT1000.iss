; UNIT 1000 (Transistor Labs fork): the Windows installer.  ISCC /DAppVersion=x.y.z MatrixEditor.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define Artefacts "..\..\..\build\plugin_matrix1000_artefacts\Release"

[Setup]
AppId={{7C3E5A19-2B84-4F6D-9E1A-3D5B8C7F2A40}
AppName=UNIT 1000
AppVersion={#AppVersion}
AppVerName=UNIT 1000 {#AppVersion}
AppPublisher=Transistor Labs
DefaultDirName={autopf}\Transistor Labs\UNIT 1000
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=..\..\..\dist
OutputBaseFilename=UNIT-1000-{#AppVersion}-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Types]
Name: "full";   Description: "VST3 plug-in and standalone app"
Name: "custom"; Description: "Choose components"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in"; Types: full custom
Name: "app";  Description: "Standalone app"; Types: full custom

[Files]
Source: "{#Artefacts}\VST3\UNIT 1000.vst3\*"; DestDir: "{commoncf64}\VST3\UNIT 1000.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\UNIT 1000.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\UNIT 1000"; Filename: "{app}\UNIT 1000.exe"; Components: app
