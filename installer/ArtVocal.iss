; Instalador do Art Vocal (VST3) - Inno Setup 6
#define AppVersion "0.1.0"

[Setup]
AppId={{6E1D7B2C-5A44-4C0B-9D71-0A47F0CA1001}
AppName=Art Vocal
AppVersion={#AppVersion}
AppPublisher=ArtAudio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
CreateUninstallRegKey=yes
Uninstallable=yes
UninstallFilesDir={commonappdata}\ArtVocal\uninstall
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir=..\installer_out
OutputBaseFilename=ArtVocal-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Files]
Source: "..\build\ArtVocal_artefacts\Release\VST3\Art Vocal.vst3\*"; DestDir: "{commoncf64}\VST3\Art Vocal.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[Messages]
FinishedLabel=O Art Vocal foi instalado em %n%nC:\Program Files\Common Files\VST3%n%nAbra sua DAW e reescaneie os plugins VST3.
