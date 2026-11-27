#define AppVer GetEnv("SEKTOR_VERSION")
[Setup]
AppName=Sektor
AppVersion={#AppVer}
AppPublisher=Loop Cult
AppPublisherURL=https://loopcult.com
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
Uninstallable=yes
OutputDir=..\out
OutputBaseFilename=Sektor-{#AppVer}-Windows
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
LicenseFile=..\LICENSE

[Files]
Source: "..\stage\Sektor.vst3\*"; DestDir: "{commoncf64}\VST3\Sektor.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
