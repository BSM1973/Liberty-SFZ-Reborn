#define Publisher "Liberty Music Software"
#define Product "Liberty SFZ Reborn"

[Setup]
AppId=com.libertymusicsoftware.sfzreborn.library.{#PackId}
AppName={#PackName}
AppVerName={#Product} - {#PackName} {#PackVersion}
AppPublisher={#Publisher}
AppVersion={#PackVersion}
VersionInfoVersion={#PackVersion}.0
VersionInfoCompany={#Publisher}
DefaultDirName={autopf}\{#Publisher}\{#Product} Libraries\{#PackId}
DisableDirPage=yes
UsePreviousAppDir=no
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
SetupMutex=LibertySFZRebornLibrary-{#PackId}
OutputBaseFilename=Liberty-SFZ-Reborn-{#PackId}-{#PackVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
#ifdef SplitPayload
DiskSpanning=yes
DiskSliceSize=1500000000
SlicesPerDisk=1
#endif
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#PackSource}\Content\*"; DestDir: "{commonappdata}\{#Publisher}\{#Product}\Libraries\{#PackId}\Content"; Flags: ignoreversion recursesubdirs createallsubdirs
#if FileExists(PackSource + "\manifest.sig")
Source: "{#PackSource}\manifest.sig"; DestDir: "{commonappdata}\{#Publisher}\{#Product}\Libraries\{#PackId}"; Flags: ignoreversion
#endif
Source: "{#PackSource}\manifest.json"; DestDir: "{commonappdata}\{#Publisher}\{#Product}\Libraries\{#PackId}"; Flags: ignoreversion
