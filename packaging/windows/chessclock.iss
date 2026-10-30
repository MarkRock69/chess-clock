; Inno Setup script for the Windows installer.
; Compile with:
;   ISCC.exe /DAppVersion=1.0 /DSourceDir=C:\path\to\deployed\folder chessclock.iss
; SourceDir is the folder holding chessclock.exe plus the Qt files from windeployqt.

#ifndef AppVersion
  #define AppVersion "dev"
#endif
#ifndef SourceDir
  #error SourceDir must be defined, e.g. /DSourceDir=C:\path\to\deployed\folder
#endif

[Setup]
; Never change the AppId: Windows uses it to recognise upgrades of the same program.
AppId={{2A9808C5-21A8-47E1-98CE-EB21AD584A4D}
AppName=Chess Clock
AppVersion={#AppVersion}
AppPublisher=MarkRock69
AppPublisherURL=https://github.com/MarkRock69/chess-clock
DefaultDirName={autopf}\Chess Clock
DefaultGroupName=Chess Clock
DisableProgramGroupPage=yes
LicenseFile=..\..\LICENSE
SetupIconFile=chessclock.ico
UninstallDisplayIcon={app}\chessclock.exe
OutputBaseFilename=chessclockadv-{#AppVersion}-windows-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Installs for all users by default; the user can choose "only for me" in the dialog.
PrivilegesRequiredOverridesAllowed=dialog

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Chess Clock"; Filename: "{app}\chessclock.exe"
Name: "{autodesktop}\Chess Clock"; Filename: "{app}\chessclock.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\chessclock.exe"; Description: "Start Chess Clock"; Flags: nowait postinstall skipifsilent
