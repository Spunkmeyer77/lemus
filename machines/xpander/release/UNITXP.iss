; UNIT XP (Transistor Labs fork): the Windows installer.  ISCC /DAppVersion=x.y.z UNITXP.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define Artefacts "..\..\..\build\plugin_xpander_artefacts\Release"

[Setup]
AppId={{34796F48-ECA1-431F-A63C-D770A5A1D58C}
AppName=UNIT XP
AppVersion={#AppVersion}
AppVerName=UNIT XP {#AppVersion}
AppPublisher=Transistor Labs
DefaultDirName={autopf}\Transistor Labs\UNIT XP
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=..\..\..\dist
OutputBaseFilename=UNIT-XP-{#AppVersion}-Windows-Setup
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
Source: "{#Artefacts}\VST3\UNIT XP.vst3\*"; DestDir: "{commoncf64}\VST3\UNIT XP.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\UNIT XP.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\UNIT XP"; Filename: "{app}\UNIT XP.exe"; Components: app
