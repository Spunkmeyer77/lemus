; TR-6oh6 (Transistor Labs fork): the Windows installer.  ISCC /DAppVersion=x.y.z TR6oh6.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define Artefacts "..\..\..\build\plugin_tr606_artefacts\Release"

[Setup]
AppId={{E248E1B1-A7B2-4FCD-879D-EA8CA8509C6F}
AppName=TR-6oh6
AppVersion={#AppVersion}
AppVerName=TR-6oh6 {#AppVersion}
AppPublisher=Transistor Labs
DefaultDirName={autopf}\Transistor Labs\TR-6oh6
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=..\..\..\dist
OutputBaseFilename=TR-6oh6-{#AppVersion}-Windows-Setup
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
Source: "{#Artefacts}\VST3\TR-6oh6.vst3\*"; DestDir: "{commoncf64}\VST3\TR-6oh6.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\TR-6oh6.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\TR-6oh6"; Filename: "{app}\TR-6oh6.exe"; Components: app
