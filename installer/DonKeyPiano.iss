; Instalador de Windows para Don-Key Piano (Inno Setup 6)
; Instala VST3 (C:\Program Files\Common Files\VST3\Don-Key Piano.vst3)
; y la app Standalone + script de descarga de librerias open source.

#ifndef AppVersion
  #define AppVersion "0.2.0"
#endif
#ifndef Vst3Dir
  #define Vst3Dir "..\build\DonKeyPiano_artefacts\Release\VST3"
#endif
#ifndef StandaloneDir
  #define StandaloneDir "..\build\DonKeyPiano_artefacts\Release\Standalone"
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
AppVerName=Don-Key Piano {#AppVersion}
AppPublisher=Manuel Camargo (Don-Key)
AppPublisherURL=https://github.com/manueljcamargop/Don-Key-Piano
DefaultDirName={commonpf64}\Don-Key\Don-Key Piano
DefaultGroupName=Don-Key Piano
DisableProgramGroupPage=yes
LicenseFile={#RootDir}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename=Don-Key Piano {#AppVersion} (Windows x64) Instalador
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=Don-Key Piano {#AppVersion} (VST3 / Standalone)

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#Vst3Dir}\Don-Key Piano.vst3\*"; DestDir: "{commoncf64}\VST3\Don-Key Piano.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StandaloneDir}\Don-Key Piano.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RootDir}\scripts\download_samples.ps1"; DestDir: "{app}\scripts"; Flags: ignoreversion
Source: "{#RootDir}\CREDITS.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RootDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RootDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Don-Key Piano"; Filename: "{app}\Don-Key Piano.exe"
Name: "{group}\Descargar Librerias de Piano (Salamander + Upright)"; Filename: "powershell.exe"; Parameters: "-ExecutionPolicy Bypass -File ""{app}\scripts\download_samples.ps1"" -SamplesDir ""{commonappdata}\DonKeyPiano\Samples"""

[Run]
Filename: "powershell.exe"; Parameters: "-ExecutionPolicy Bypass -File ""{app}\scripts\download_samples.ps1"" -SamplesDir ""{commonappdata}\DonKeyPiano\Samples"""; Description: "Descargar librerias de piano open source ahora (~740 MB)"; Flags: postinstall nowait skipifsilent unchecked

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Don-Key Piano.vst3"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Don-Key Piano.vst3"
