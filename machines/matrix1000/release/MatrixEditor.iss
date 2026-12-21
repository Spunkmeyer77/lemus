; Matrix Editor (Transistor Labs fork): the Windows installer.  ISCC /DAppVersion=x.y.z MatrixEditor.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define Artefacts "..\..\..\build\plugin_matrix1000_artefacts\Release"

[Setup]
AppId={{4F1B7C2E-9A63-4D58-B0E2-6C1D8A3F5E71}
AppName=Matrix Editor
AppVersion={#AppVersion}
AppVerName=Matrix Editor {#AppVersion}
AppPublisher=Transistor Labs
DefaultDirName={autopf}\Transistor Labs\Matrix Editor
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=..\..\..\dist
OutputBaseFilename=Matrix-Editor-{#AppVersion}-Windows-Setup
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
Source: "{#Artefacts}\VST3\Matrix Editor.vst3\*"; DestDir: "{commoncf64}\VST3\Matrix Editor.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\Matrix Editor.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Matrix Editor"; Filename: "{app}\Matrix Editor.exe"; Components: app
