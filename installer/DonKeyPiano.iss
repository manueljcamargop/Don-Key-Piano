; Instalador de Windows Full para Don-Key Piano (Inno Setup 6)
; Incluye VST3, Standalone y las librerias Salamander Grand V3 + Upright Piano KW.
; Soporta opcionalmente Accurate-Salamander V6+ (CC-BY 3.0) y The bitKlavier Grand (CC-BY 4.0).

#ifndef AppVersion
  #define AppVersion "1.0.3"
#endif
#ifndef Vst3Dir
  #define Vst3Dir "..\build\DonKeyPiano_artefacts\Release\VST3"
#endif
#ifndef StandaloneDir
  #define StandaloneDir "..\build\DonKeyPiano_artefacts\Release\Standalone"
#endif
#ifndef SamplesDir
  #define SamplesDir "..\assets\samples"
#endif
#ifndef RootDir
  #define RootDir ".."
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

[Setup]
AppId={{9E5B2D41-7C38-4E9B-812A-4D4B506E0200}
AppName=Don-Key Piano
AppVersion={#AppVersion}
AppVerName=Don-Key Piano {#AppVersion} (Full)
AppPublisher=Don-Key Audio (Manuel Camargo)
AppPublisherURL=https://github.com/manueljcamargop/Don-Key-Piano
DefaultDirName={commonpf64}\Don-Key\Don-Key Piano
DefaultGroupName=Don-Key Piano
DisableDirPage=yes
DirExistsWarning=no
UsePreviousAppDir=no
DisableProgramGroupPage=yes
DisableReadyPage=no
LicenseFile={#RootDir}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename=Don-Key Piano {#AppVersion} (Windows x64) Instalador
Compression=lzma2
SolidCompression=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=Don-Key Piano {#AppVersion} (VST3 / Standalone)
UninstallFilesDir={commonpf64}\Don-Key\Don-Key Piano
VersionInfoCompany=Don-Key Audio
VersionInfoDescription=Instalador de Don-Key Piano
VersionInfoProductName=Don-Key Piano
VersionInfoProductVersion={#AppVersion}

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#Vst3Dir}\Don-Key Piano.vst3\*"; DestDir: "{commoncf64}\VST3\Don-Key Piano.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StandaloneDir}\Don-Key Piano.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SamplesDir}\*"; DestDir: "{commonappdata}\DonKeyPiano\Samples"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: ".gitkeep"
Source: "{#RootDir}\CREDITS.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RootDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RootDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Don-Key Piano"; Filename: "{app}\Don-Key Piano.exe"

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Don-Key Piano.vst3"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Don-Key Piano.vst3"
Type: filesandordirs; Name: "{commonappdata}\DonKeyPiano\Samples"
