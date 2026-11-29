; Halden VT-4 — Windows installer (Inno Setup 6)
; Built by CI:  ISCC /DAppVersion=x.y.z /DSourceDir=<folder with "Halden VT-4.vst3"> HaldenVT4.iss
;
; An update replaces the plug-in cleanly: the old bundle is removed first
; (including copies left inside a stray "VST3\VST3" folder by unzipping by
; hand), the new one is written whole, and a host that still has the plug-in
; open is asked to close, so the file is never half-replaced.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\build\HaldenVT4_artefacts\Release\VST3"
#endif

[Setup]
AppId={{6E1B2C55-9D3A-4C1E-A0B7-48767434484C}
AppName=Halden VT-4
AppVersion={#AppVersion}
AppVerName=Halden VT-4 {#AppVersion}
AppPublisher=Moon Music Label
VersionInfoVersion={#AppVersion}
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
UsePreviousAppDir=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=force
RestartApplications=no
OutputBaseFilename=HaldenVT4-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
Uninstallable=yes
UninstallDisplayName=Halden VT-4 (VST3)
UninstallFilesDir={commonappdata}\Moon Music Label\Halden VT-4\uninstall

[Languages]
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[InstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Halden VT-4.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\VST3\Halden VT-4.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\HaldenVT4-Windows\VST3\Halden VT-4.vst3"

[Files]
Source: "{#SourceDir}\Halden VT-4.vst3\*"; DestDir: "{commoncf64}\VST3\Halden VT-4.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Halden VT-4.vst3"

[Messages]
ru.FinishedLabel=Halden VT-4 установлен в папку C:\Program Files\Common Files\VST3.%n%nОткройте DAW: плагин появится у производителя Moon Music Label. Старые проекты найдут его сами.
en.FinishedLabel=Halden VT-4 is installed in C:\Program Files\Common Files\VST3.%n%nOpen your DAW: the plug-in is listed under Moon Music Label. Existing projects find it automatically.
