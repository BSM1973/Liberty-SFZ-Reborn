#define Product "Liberty SFZ Reborn"
#define Publisher "Liberty Music Software"

[Setup]
AppId=com.libertymusicsoftware.sfzreborn
AppName={#Product}
AppVersion={#ProductVersion}
AppPublisher={#Publisher}
VersionInfoVersion={#ProductVersion}.0
VersionInfoCompany={#Publisher}
DefaultDirName={autopf}\{#Publisher}\{#Product}
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\{#Product}.exe
OutputBaseFilename=Liberty-SFZ-Reborn-{#ProductVersion}-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#Artifacts}\Standalone\{#Product}.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Artifacts}\VST3\{#Product}.vst3\*"; DestDir: "{commoncf64}\VST3\{#Product}.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#Publisher}\{#Product}"; Filename: "{app}\{#Product}.exe"
