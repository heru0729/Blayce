; NEXUS installer (Inno Setup 6).
;
; Build via scripts/build-installer.ps1, which passes:
;   /DMyAppVersion=<version>   (from the package VERSION file)
;   /DSourceDir=<abs path>     (staged package root: dist\package\NEXUS)
;   /DOutputDir=<abs path>     (where NEXUS-Setup.exe is written)
; The defaults below make a manual ISCC compile from the repo root work
; after scripts/package-release.ps1 has staged dist\package\NEXUS.
;
; Install contract:
; - Per-user install, no administrator rights (PrivilegesRequired=lowest).
; - Default directory %LOCALAPPDATA%\Programs\NEXUS (same as install.ps1).
; - The Start Menu / Desktop "NEXUS" shortcut launches bin\nexus-tray.exe
;   (tray resident; opens the Web GUI). The tray starts the local server.
; - Optional logon autostart: HKCU\...\Run value "NEXUS" =
;   "<install>\bin\nexus-tray.exe --autostart".
; - User data under %LOCALAPPDATA%\NEXUS (models, conversations, settings)
;   is never created, modified, or deleted by install, upgrade, or
;   uninstall. It is a different directory from the install directory.
; - Upgrade/uninstall stops the resident tray (and its server) before any
;   file is replaced or removed.

#ifndef MyAppVersion
  #define MyAppVersion "1.1.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\dist\package\NEXUS"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

#define MyAppName "NEXUS"
#define MyAppPublisher "BLAYCE"
#define MyAppExeName "nexus-tray.exe"
#define RunKey "Software\Microsoft\Windows\CurrentVersion\Run"

[Setup]
; Fixed AppId: upgrades must keep matching the previous installation.
AppId={{9821DCAA-7938-496E-AC65-1EE7469DAC2F}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
VersionInfoVersion={#MyAppVersion}
VersionInfoProductName={#MyAppName}
VersionInfoDescription={#MyAppName} Setup
DefaultDirName={localappdata}\Programs\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
; The install location is part of the contract (autostart, shortcuts and
; update.ps1 all assume it); /DIR= still works for silent installs.
DisableDirPage=yes
PrivilegesRequired=lowest
; x64 (deprecated alias of x64os in Inno Setup 6.3+) also compiles on
; older preinstalled Inno Setup 6 versions; NEXUS ships x64 only.
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
; Windows 11 x64 (build 22000) or later, matching install.ps1.
MinVersion=10.0.22000
OutputDir={#OutputDir}
OutputBaseFilename=NEXUS-Setup
SetupIconFile=..\assets\nexus.ico
; Multiple resolutions (100%-400%, rendered by branding/build-icons.py)
; so high-DPI displays stay sharp; Inno Setup picks the closest fit.
; The small image area is ~55x58, so its master is square-ish logo-only.
WizardImageFile=..\branding\installer-welcome-100.png,..\branding\installer-welcome-150.png,..\branding\installer-welcome-200.png,..\branding\installer-welcome-250.png,..\branding\installer-welcome-300.png,..\branding\installer-welcome-400.png
WizardSmallImageFile=..\branding\installer-header-100.png,..\branding\installer-header-150.png,..\branding\installer-header-200.png,..\branding\installer-header-250.png,..\branding\installer-header-300.png,..\branding\installer-header-400.png
WizardStyle=modern
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\bin\{#MyAppExeName}
Compression=lzma2/ultra64
SolidCompression=yes
; The resident tray/server are stopped explicitly in [Code]; do not let
; Restart Manager prompt about (or close) unrelated processes.
CloseApplications=no
RestartApplications=no
LanguageDetectionMethod=uilanguage
ShowLanguageDialog=auto

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"

[Tasks]
Name: "autostart"; Description: "Windowsログイン時に自動起動"; GroupDescription: "自動起動:"; Flags: checkedonce
Name: "desktopicon"; Description: "デスクトップにショートカットを作成"; GroupDescription: "ショートカット:"; Flags: unchecked

[Files]
; The whole staged package: bin\ (nexus.exe, nexus-server.exe,
; nexus-tray.exe, MinGW DLLs, gui\), docs\, dev\, install/update/
; uninstall/verify scripts, README, LICENSE, VERSION, DISTRIBUTION.
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
; Drop stale Web GUI files from a previous version before copying the new
; ones (Inno Setup never removes files that disappeared from a package).
; This only touches the install directory, never %LOCALAPPDATA%\NEXUS.
Type: filesandordirs; Name: "{app}\bin\gui"

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\bin\{#MyAppExeName}"; Comment: "NEXUS - タスクトレイ常駐＋Web GUIを開く"
Name: "{group}\{#MyAppName}のアンインストール"; Filename: "{uninstallexe}"; Comment: "NEXUSをアンインストール"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\bin\{#MyAppExeName}"; Comment: "NEXUS - タスクトレイ常駐＋Web GUIを開く"; Tasks: desktopicon

[Registry]
; Logon autostart for the tray resident. uninsdeletevalue removes it on
; uninstall; [Code] also removes it when the task is unchecked on upgrade.
Root: HKCU; Subkey: "{#RunKey}"; ValueType: string; ValueName: "{#MyAppName}"; ValueData: """{app}\bin\{#MyAppExeName}"" --autostart"; Tasks: autostart; Flags: uninsdeletevalue

[Run]
; Launch the tray after setup finishes; on first launch it opens the
; Web GUI in the default browser. Skipped for silent installs.
Filename: "{app}\bin\{#MyAppExeName}"; Description: "NEXUSを起動（タスクトレイ常駐＋GUIを開く）"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[Code]
const
  RunKeyPath = 'Software\Microsoft\Windows\CurrentVersion\Run';

procedure KillImage(const ImageName: String; const Force: Boolean);
var
  ResultCode: Integer;
  Params: String;
begin
  Params := '/IM ' + ImageName + ' /T';
  if Force then
    Params := Params + ' /F';
  { Exit code 128 ("process not found") is fine: nothing was running. }
  Exec(ExpandConstant('{sys}\taskkill.exe'), Params, '', SW_HIDE,
    ewWaitUntilTerminated, ResultCode);
end;

{ Stop the resident tray first (so it cannot restart the server), then
  the server it spawned. Graceful WM_CLOSE first, then forced. }
procedure StopNexusProcesses;
begin
  KillImage('nexus-tray.exe', False);
  Sleep(1000);
  KillImage('nexus-tray.exe', True);
  KillImage('nexus-server.exe', False);
  Sleep(500);
  KillImage('nexus-server.exe', True);
  Sleep(500);
end;

procedure DeleteAutostartValue;
begin
  RegDeleteValue(HKEY_CURRENT_USER, RunKeyPath, 'NEXUS');
end;

{ Shortcuts left by older installers (install.ps1 used to point "NEXUS"
  at nexus.exe and even older builds created "NEXUS CLI"). The current
  "NEXUS" shortcuts are owned by Inno Setup and removed automatically;
  only the legacy names need explicit cleanup here. }
procedure DeleteLegacyShortcuts;
begin
  DeleteFile(ExpandConstant('{userprograms}\NEXUS\NEXUS CLI.lnk'));
  DeleteFile(ExpandConstant('{autodesktop}\NEXUS CLI.lnk'));
  DeleteFile(ExpandConstant('{userdesktop}\NEXUS CLI.lnk'));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  AppDir, UserDataDir: String;
begin
  Result := '';
  AppDir := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  UserDataDir := RemoveBackslashUnlessRoot(
    ExpandConstant('{localappdata}\NEXUS'));
  { Refuse to install into (or over) the user-data directory: models,
    conversations and settings there must never be touched. }
  if SameText(AppDir, UserDataDir) or
     (Pos(Lowercase(UserDataDir) + '\', Lowercase(AppDir) + '\') = 1) then
  begin
    Result := 'NEXUS cannot be installed into the user-data directory ' +
      UserDataDir + '. Choose a different directory.';
    Exit;
  end;
  { Upgrade path: stop the resident tray/server before overwriting any
    executable. On a fresh install this is a no-op. }
  StopNexusProcesses;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    { Unchecking autostart on upgrade must remove a Run value written by
      a previous install; [Registry] only ever adds it. }
    if not WizardIsTaskSelected('autostart') then
      DeleteAutostartValue;
    DeleteLegacyShortcuts;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    { Stop the resident tray/server before files are removed, and remove
      the autostart entry even if it was created by install.ps1 rather
      than by this installer. User data under %LOCALAPPDATA%\NEXUS is
      deliberately left untouched. }
    StopNexusProcesses;
    DeleteAutostartValue;
    DeleteLegacyShortcuts;
  end;
end;
