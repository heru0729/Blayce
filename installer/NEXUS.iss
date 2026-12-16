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
; - Interactive runs over an existing installation show a maintenance
;   page: update (only when the installed version is older; the default
;   choice), repair, modify (task settings only), or uninstall. When
;   the installed version is newer, repair is labelled as a downgrade
;   and asks for confirmation. Silent and fresh installs skip the page.
; - In-app update runs pass /VERYSILENT /NEXUSUPDATE=1 (launched by
;   nexus-server after downloading this installer from the official
;   GitHub release and verifying its SHA-256 against checksums.txt).
;   They never downgrade, preserve the autostart/desktop-shortcut
;   settings instead of applying task defaults, and relaunch the tray
;   (which opens the GUI) when done.

#ifndef MyAppVersion
  #define MyAppVersion "2.0.0"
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
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion; Check: ShouldInstallFiles

[InstallDelete]
; Drop stale Web GUI files from a previous version before copying the new
; ones (Inno Setup never removes files that disappeared from a package).
; This only touches the install directory, never %LOCALAPPDATA%\NEXUS.
Type: filesandordirs; Name: "{app}\bin\gui"; Check: ShouldInstallFiles

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\bin\{#MyAppExeName}"; Comment: "NEXUS - タスクトレイ常駐＋Web GUIを開く"; Check: ShouldInstallFiles
Name: "{group}\{#MyAppName}のアンインストール"; Filename: "{uninstallexe}"; Comment: "NEXUSをアンインストール"; Check: ShouldInstallFiles
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\bin\{#MyAppExeName}"; Comment: "NEXUS - タスクトレイ常駐＋Web GUIを開く"; Tasks: desktopicon; Check: ShouldInstallFiles

[Registry]
; Logon autostart for the tray resident. uninsdeletevalue removes it on
; uninstall; [Code] also removes it when the task is unchecked on upgrade.
Root: HKCU; Subkey: "{#RunKey}"; ValueType: string; ValueName: "{#MyAppName}"; ValueData: """{app}\bin\{#MyAppExeName}"" --autostart"; Tasks: autostart; Flags: uninsdeletevalue; Check: ShouldInstallFiles

[Run]
; Launch the tray after setup finishes; on first launch it opens the
; Web GUI in the default browser. Skipped for silent installs.
Filename: "{app}\bin\{#MyAppExeName}"; Description: "NEXUSを起動（タスクトレイ常駐＋GUIを開く）"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent; Check: ShouldInstallFiles

[Code]
const
  RunKeyPath = 'Software\Microsoft\Windows\CurrentVersion\Run';
  { Per-user uninstall registration written by Inno Setup for AppId. }
  UninstallKeyPath =
    'Software\Microsoft\Windows\CurrentVersion\Uninstall\' +
    '{9821DCAA-7938-496E-AC65-1EE7469DAC2F}_is1';
  ModeRepair = 0;
  ModeModify = 1;
  ModeUninstall = 2;
  { Update is a normal install (file replacement + resident restart,
    user data kept), offered only over an older installed version. }
  ModeUpdate = 3;

var
  MaintenancePage: TInputOptionWizardPage;
  MaintenanceMode: Integer;
  { Maps maintenance page option indexes to Mode* values; the option
    list varies with the installed version, so indexes are not modes. }
  MaintenanceOptionModes: array of Integer;
  ExistingInstall: Boolean;
  ExistingVersion: String;
  ExistingUninstallString: String;
  { -1: installed is older, 0: same or unknown, 1: installed is newer. }
  ExistingVersionCmp: Integer;
  ExitingForUninstall: Boolean;
  { /NEXUSUPDATE=1: silent in-place update launched by nexus-server. }
  InAppUpdate: Boolean;
  { Settings captured before setup touches anything, so an in-app
    update can preserve them instead of applying task defaults. }
  AutostartExisted: Boolean;
  DesktopLinkExisted: Boolean;

{ [Files]/[Icons]/[Registry]/[Run] entries are skipped in modify mode:
  only the task settings (autostart, desktop shortcut) are applied. }
function ShouldInstallFiles: Boolean;
begin
  Result := MaintenanceMode <> ModeModify;
end;

{ Reads one dot-separated numeric component starting at StartPos and
  advances StartPos past it. Missing components and non-numeric suffixes
  (e.g. "-rc1") count as 0 / are ignored, so "1.1" = "1.1.0". }
function VersionComponent(const Version: String;
  var StartPos: Integer): Integer;
var
  EndPos, I: Integer;
  Part, NumStr: String;
begin
  if StartPos > Length(Version) then
  begin
    Result := 0;
    Exit;
  end;
  EndPos := StartPos;
  while (EndPos <= Length(Version)) and (Version[EndPos] <> '.') do
    Inc(EndPos);
  Part := Copy(Version, StartPos, EndPos - StartPos);
  StartPos := EndPos + 1;
  NumStr := '';
  I := 1;
  while (I <= Length(Part)) and (Part[I] >= '0') and (Part[I] <= '9') do
  begin
    NumStr := NumStr + Part[I];
    Inc(I);
  end;
  Result := StrToIntDef(NumStr, 0);
end;

{ -1 if A < B, 0 if A = B, 1 if A > B. }
function CompareVersions(const A, B: String): Integer;
var
  PosA, PosB, CompA, CompB: Integer;
begin
  PosA := 1;
  PosB := 1;
  while (PosA <= Length(A)) or (PosB <= Length(B)) do
  begin
    CompA := VersionComponent(A, PosA);
    CompB := VersionComponent(B, PosB);
    if CompA < CompB then
    begin
      Result := -1;
      Exit;
    end;
    if CompA > CompB then
    begin
      Result := 1;
      Exit;
    end;
  end;
  Result := 0;
end;

procedure DetectExistingInstall;
begin
  ExistingInstall := False;
  ExistingVersion := '';
  ExistingUninstallString := '';
  ExistingVersionCmp := 0;
  if RegQueryStringValue(HKEY_CURRENT_USER, UninstallKeyPath,
       'UninstallString', ExistingUninstallString) and
     (ExistingUninstallString <> '') then
  begin
    ExistingInstall := True;
    RegQueryStringValue(HKEY_CURRENT_USER, UninstallKeyPath,
      'DisplayVersion', ExistingVersion);
    { Unknown installed version: keep the plain repair/modify/uninstall
      choices instead of guessing that an update applies. }
    if ExistingVersion <> '' then
      ExistingVersionCmp :=
        CompareVersions(ExistingVersion, '{#MyAppVersion}');
  end;
end;

procedure AddMaintenanceOption(const Caption: String;
  const Mode: Integer);
begin
  MaintenancePage.Add(Caption);
  SetArrayLength(MaintenanceOptionModes,
    GetArrayLength(MaintenanceOptionModes) + 1);
  MaintenanceOptionModes[GetArrayLength(MaintenanceOptionModes) - 1] :=
    Mode;
end;

{ True when launched by nexus-server's in-app update
  (/NEXUSUPDATE=1 on the command line). Parsed directly from the
  command line so it is reliable already in InitializeSetup. }
function IsInAppUpdate: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/NEXUSUPDATE=1') = 0 then
      Result := True;
end;

function InitializeSetup: Boolean;
var
  AutostartValue: String;
begin
  Result := True;
  MaintenanceMode := ModeRepair;
  InAppUpdate := IsInAppUpdate;
  DetectExistingInstall;
  Log('NEXUS setup v{#MyAppVersion}: in-app update=' +
    IntToStr(Ord(InAppUpdate)) + ', existing install=' +
    IntToStr(Ord(ExistingInstall)) + ', existing version=' +
    ExistingVersion);
  AutostartExisted :=
    RegQueryStringValue(HKEY_CURRENT_USER, RunKeyPath, 'NEXUS',
      AutostartValue) and (AutostartValue <> '');
  DesktopLinkExisted :=
    FileExists(ExpandConstant('{autodesktop}\NEXUS.lnk'));
  { An in-app update must never downgrade: nexus-server only launches
    it for a newer release, so a newer installed version means the
    state changed under it. Abort silently rather than guess. }
  if InAppUpdate and ExistingInstall and (ExistingVersionCmp > 0) then
  begin
    Log('In-app update aborted: installed v' + ExistingVersion +
      ' is newer than this installer v{#MyAppVersion}.');
    Result := False;
  end;
end;

procedure InitializeWizard;
var
  Caption, SubCaption: String;
begin
  MaintenanceMode := ModeRepair;
  ExitingForUninstall := False;
  DetectExistingInstall;
  { Maintenance choice only for interactive runs over an existing
    Inno Setup installation. Silent installs and fresh installs keep
    the plain install flow. }
  if ExistingInstall and not WizardSilent then
  begin
    Caption := 'NEXUSは既にインストールされています';
    if ExistingVersion <> '' then
      Caption := Caption + '（バージョン ' + ExistingVersion + '）';
    Caption := Caption + '。実行する操作を選んでください。';
    if ExistingVersionCmp < 0 then
    begin
      SubCaption := '更新 / 修復 / 変更 / アンインストール';
      Caption := Caption + #13#10 +
        '新しいバージョン v{#MyAppVersion} が利用できます。';
    end
    else if ExistingVersionCmp > 0 then
    begin
      SubCaption := '修復 / 変更 / アンインストール';
      Caption := Caption + #13#10 +
        '注意: このインストーラー（v{#MyAppVersion}）より新しい' +
        'バージョンがインストールされています。' +
        '「修復」を選ぶと v{#MyAppVersion} へダウングレードされます。';
    end
    else
      SubCaption := '修復 / 変更 / アンインストール';
    Caption := Caption + #13#10 +
      'ユーザーデータ（モデル・会話・設定）はどの操作でも保持されます。';
    MaintenancePage := CreateInputOptionPage(wpWelcome,
      'メンテナンス', SubCaption, Caption, True, False);
    if ExistingVersionCmp < 0 then
      AddMaintenanceOption('更新（v' + ExistingVersion +
        ' から v{#MyAppVersion} へ）', ModeUpdate);
    if ExistingVersionCmp > 0 then
      AddMaintenanceOption('修復（v{#MyAppVersion} へダウングレード）',
        ModeRepair)
    else
      AddMaintenanceOption('修復（ファイルを再配置して再起動）',
        ModeRepair);
    AddMaintenanceOption(
      '変更（自動起動・ショートカットの設定だけ変更）', ModeModify);
    AddMaintenanceOption('アンインストール', ModeUninstall);
    if ExistingVersionCmp < 0 then
      { Update is the recommended default over an older version. }
      MaintenancePage.SelectedValueIndex := 0
    else if ExistingVersionCmp > 0 then
      { Avoid an accidental downgrade: default to modify, which
        touches no files. }
      MaintenancePage.SelectedValueIndex := 1
    else
      MaintenancePage.SelectedValueIndex := 0;
  end;
end;

procedure CancelButtonClick(CurPageID: Integer; var Cancel,
  Confirm: Boolean);
begin
  if ExitingForUninstall then
    Confirm := False;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  ResultCode: Integer;
  Uninstaller: String;
begin
  Result := True;
  if (MaintenancePage <> nil) and (CurPageID = MaintenancePage.ID) then
  begin
    MaintenanceMode :=
      MaintenanceOptionModes[MaintenancePage.SelectedValueIndex];
    if (ExistingVersionCmp > 0) and (MaintenanceMode = ModeRepair) and
       (MsgBox('インストール済みの v' + ExistingVersion +
          ' を v{#MyAppVersion} へダウングレードします。' +
          'よろしいですか？', mbConfirmation, MB_YESNO) <> IDYES) then
    begin
      Result := False;
      Exit;
    end;
    if MaintenanceMode = ModeUninstall then
    begin
      { Hand off to the existing uninstaller (which stops the resident
        tray/server and keeps user data), then close this setup. }
      Uninstaller := RemoveQuotes(ExistingUninstallString);
      if Exec(Uninstaller, '', '', SW_SHOWNORMAL, ewNoWait,
           ResultCode) then
      begin
        ExitingForUninstall := True;
        Result := False;
        WizardForm.Close;
      end
      else
        MsgBox('アンインストーラーを起動できませんでした: ' +
          Uninstaller, mbError, MB_OK);
    end;
  end;
end;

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
  { Upgrade/repair path: stop the resident tray/server before
    overwriting any executable. On a fresh install this is a no-op.
    Modify mode touches no files, so the resident app keeps running. }
  if MaintenanceMode <> ModeModify then
  begin
    Log('Stopping resident tray/server before file replacement.');
    StopNexusProcesses;
    Log('Resident processes stopped.');
  end;
end;

procedure ApplyModifySettings;
var
  DesktopLink: String;
begin
  { Modify mode: [Registry]/[Icons] entries are skipped, so apply the
    two task settings directly. }
  if WizardIsTaskSelected('autostart') then
    RegWriteStringValue(HKEY_CURRENT_USER, RunKeyPath, 'NEXUS',
      '"' + ExpandConstant('{app}\bin\nexus-tray.exe') + '" --autostart')
  else
    DeleteAutostartValue;
  DesktopLink := ExpandConstant('{autodesktop}\NEXUS.lnk');
  if WizardIsTaskSelected('desktopicon') then
    CreateShellLink(DesktopLink, 'NEXUS - タスクトレイ常駐＋Web GUIを開く',
      ExpandConstant('{app}\bin\nexus-tray.exe'), '',
      ExpandConstant('{app}'),
      ExpandConstant('{app}\bin\nexus-tray.exe'), 0, SW_SHOWNORMAL)
  else
    DeleteFile(DesktopLink);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
begin
  if CurStep = ssPostInstall then
  begin
    if MaintenanceMode = ModeModify then
      ApplyModifySettings
    else if InAppUpdate then
    begin
      { Silent in-app update: task defaults must not change the user's
        settings. Restore the autostart entry / desktop shortcut
        exactly when they existed before setup ran. }
      if AutostartExisted then
        RegWriteStringValue(HKEY_CURRENT_USER, RunKeyPath, 'NEXUS',
          '"' + ExpandConstant('{app}\bin\nexus-tray.exe') +
          '" --autostart');
      if DesktopLinkExisted then
        CreateShellLink(ExpandConstant('{autodesktop}\NEXUS.lnk'),
          'NEXUS - タスクトレイ常駐＋Web GUIを開く',
          ExpandConstant('{app}\bin\nexus-tray.exe'), '',
          ExpandConstant('{app}'),
          ExpandConstant('{app}\bin\nexus-tray.exe'), 0,
          SW_SHOWNORMAL);
      DeleteLegacyShortcuts;
    end
    else
    begin
      { Unchecking autostart on upgrade must remove a Run value written
        by a previous install; [Registry] only ever adds it. }
      if not WizardIsTaskSelected('autostart') then
        DeleteAutostartValue;
      DeleteLegacyShortcuts;
    end;
  end
  else if (CurStep = ssDone) and InAppUpdate and WizardSilent then
  begin
    { The [Run] postinstall launch is skipifsilent, so relaunch the
      tray explicitly: a manual (non-autostart) tray launch opens the
      Web GUI, completing the in-app update without a page visit. }
    if Exec(ExpandConstant('{app}\bin\nexus-tray.exe'), '',
         ExpandConstant('{app}'), SW_SHOWNORMAL, ewNoWait,
         ResultCode) then
      Log('In-app update done; tray relaunched.')
    else
      Log('In-app update done, but tray relaunch failed: ' +
        IntToStr(ResultCode));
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
