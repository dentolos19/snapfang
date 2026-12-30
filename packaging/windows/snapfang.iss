; Run through scripts/package_windows.ps1, which sets the version.
#ifndef Version
  #error Pass the version with /DVersion
#endif
#define Url "https://github.com/dentolos19/snapfang"

[Setup]
; Windows recognizes an installed Snapfang by this, so it must never change.
AppId=me.dennise.snapfang
AppName=Snapfang
AppVersion={#Version}
AppPublisher=dentolos19
AppPublisherURL={#Url}
AppSupportURL={#Url}/issues
AppUpdatesURL={#Url}/releases
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2/max
DefaultDirName={autopf}\Snapfang
DisableProgramGroupPage=yes
OutputBaseFilename=snapfang-windows-x64-setup
OutputDir=dist
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
SetupIconFile=windows\icon.ico
SolidCompression=yes
SourceDir=..\..
UninstallDisplayIcon={app}\snapfang.exe
UninstallDisplayName=Snapfang
; The entry for starting at sign-in belongs to the user, also when Snapfang is installed for everyone.
UsedUserAreasWarning=no
VersionInfoVersion={#Version}
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "snapfang.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "vcruntime140.dll"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Snapfang"; Filename: "{app}\snapfang.exe"
Name: "{autodesktop}\Snapfang"; Filename: "{app}\snapfang.exe"; Tasks: desktopicon

[Registry]
; Snapfang writes this entry itself, see src/login.blood. Only removes it together with the app.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "Snapfang"; Flags: dontcreatekey uninsdeletevalue

[Run]
Filename: "{app}\snapfang.exe"; Description: "{cm:LaunchProgram,Snapfang}"; Flags: nowait postinstall skipifsilent

[Code]
// Closing the window only hides Snapfang in the tray, and ending it by force would ruin a recording.
function AskToQuit: Boolean;
begin
  Result := True;
  while Result and (FindWindowByClassName('SnapfangTray') <> 0) do
    Result := SuppressibleMsgBox('Snapfang is still running. Quit it from its tray icon, then choose Retry.',
      mbError, MB_RETRYCANCEL, IDCANCEL) = IDRETRY;
end;

function InitializeSetup: Boolean;
begin
  Result := AskToQuit;
end;

function InitializeUninstall: Boolean;
begin
  Result := AskToQuit;
end;
