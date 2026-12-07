!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "StrFunc.nsh"
${StrStr}
${UnStrRep}

!define APPNAME "NEXUS"
!ifndef VERSION
!define VERSION "1.0.0-rc.9"
!endif
!define PUBLISHER "NEXUS Project"
!define STAGE "..\dist\stage"

Name "${APPNAME} ${VERSION}"
!ifndef OUTFILE
!define OUTFILE "..\dist\NEXUS-${VERSION}-Setup.exe"
!endif
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\NEXUS"
InstallDirRegKey HKCU "Software\NEXUS" "InstallDir"
RequestExecutionLevel user
Unicode True
SetCompressor /SOLID lzma

VIProductVersion "1.0.0.9"
VIAddVersionKey "ProductName" "NEXUS"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "NEXUS local LLM platform installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "NEXUS Project"

!define MUI_ABORTWARNING
!define MUI_ICON "..\hub\nexus.ico"
!define MUI_UNICON "..\hub\nexus.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "nexus-welcome.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "nexus-header.bmp"
!define MUI_HEADERIMAGE_RIGHT
!define MUI_FINISHPAGE_RUN "$INSTDIR\nexus.exe"
!define MUI_FINISHPAGE_RUN_PARAMETERS "tui"
!define MUI_FINISHPAGE_RUN_TEXT "Launch NEXUS TUI"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "NEXUS Runtime, CLI and TUI (required)" SEC_CORE
    SectionIn RO
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    File /r "${STAGE}\*.*"

    CreateDirectory "$SMPROGRAMS\NEXUS"
    CreateShortcut "$SMPROGRAMS\NEXUS\NEXUS TUI.lnk" "$INSTDIR\nexus.exe" "tui"
    CreateShortcut "$SMPROGRAMS\NEXUS\NEXUS CLI.lnk" "$INSTDIR\nexus.exe"
    CreateShortcut "$SMPROGRAMS\NEXUS\Uninstall NEXUS.lnk" "$INSTDIR\Uninstall.exe"

    WriteUninstaller "$INSTDIR\Uninstall.exe"

    WriteRegStr HKCU "Software\NEXUS" "InstallDir" "$INSTDIR"

    ; Add this installation to the per-user PATH without touching Machine PATH
    ; or duplicating an existing entry. The exact entry is recorded so the
    ; uninstaller removes only what this installer added.
    ReadRegStr $0 HKCU "Environment" "PATH"
    StrCpy $1 ";$0;"
    ${StrStr} $2 "$1" ";$INSTDIR;"
    StrCmp $2 "" 0 nexus_path_done
    StrCmp $0 "" 0 nexus_path_append
    StrCpy $0 "$INSTDIR"
    Goto nexus_path_write
nexus_path_append:
    StrCpy $0 "$0;$INSTDIR"
nexus_path_write:
    WriteRegExpandStr HKCU "Environment" "PATH" "$0"
    WriteRegStr HKCU "Software\NEXUS" "PathEntry" "$INSTDIR"
    System::Call 'user32::SendMessageTimeoutW(i 0xffff, i 0x1A, i 0, w "Environment", i 2, i 5000, *i .r3)'
nexus_path_done:
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "DisplayName" "NEXUS"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "Publisher" "${PUBLISHER}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "DisplayIcon" "$INSTDIR\nexus.ico"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "NoModify" 1
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "NoRepair" 1
SectionEnd

Section "Desktop shortcut" SEC_DESKTOP
    SetShellVarContext current
    CreateShortcut "$DESKTOP\NEXUS TUI.lnk" "$INSTDIR\nexus.exe" "tui"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
!insertmacro MUI_DESCRIPTION_TEXT ${SEC_CORE} \
    "NEXUS Runtime, nexus CLI, NEXUS TUI, API server, and documentation."
!insertmacro MUI_DESCRIPTION_TEXT ${SEC_DESKTOP} \
    "Create a NEXUS TUI shortcut on the desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
    SetShellVarContext current

    Delete "$SMPROGRAMS\NEXUS\NEXUS TUI.lnk"
    Delete "$SMPROGRAMS\NEXUS\NEXUS CLI.lnk"
    Delete "$SMPROGRAMS\NEXUS\NEXUS Hub.lnk"
    Delete "$SMPROGRAMS\NEXUS\Uninstall NEXUS.lnk"
    RMDir "$SMPROGRAMS\NEXUS"
    Delete "$DESKTOP\NEXUS TUI.lnk"
    Delete "$DESKTOP\NEXUS Hub.lnk"

    RMDir /r "$INSTDIR\docs"
    Delete "$INSTDIR\NEXUSHub.exe"
    Delete "$INSTDIR\nexus.exe"
    Delete "$INSTDIR\nexus-server.exe"
    Delete "$INSTDIR\nexus.ico"
    Delete "$INSTDIR\Uninstall.exe"
    Delete "$INSTDIR\README.md"
    Delete "$INSTDIR\LICENSE"
    Delete "$INSTDIR\LICENSES.md"
    Delete "$INSTDIR\verify-offline.ps1"
    Delete "$INSTDIR\libstdc++-6.dll"
    Delete "$INSTDIR\libgcc_s_seh-1.dll"
    Delete "$INSTDIR\libwinpthread-1.dll"

    ; Remove only the PATH entry recorded by this installer. Machine PATH and
    ; unrelated user entries are never rewritten.
    ReadRegStr $0 HKCU "Software\NEXUS" "PathEntry"
    StrCmp $0 "" nexus_path_skip
    ReadRegStr $1 HKCU "Environment" "PATH"
    StrCmp $1 "" nexus_path_skip
    StrCpy $2 ";$1;"
    ${UnStrRep} $2 "$2" ";$0;" ";"
    StrCpy $3 $2 1
    StrCmp $3 ";" 0 +2
    StrCpy $2 $2 "" 1
    StrCpy $3 $2 1 -1
    StrCmp $3 ";" 0 +2
    StrCpy $2 $2 -1
    WriteRegExpandStr HKCU "Environment" "PATH" "$2"
    DeleteRegValue HKCU "Software\NEXUS" "PathEntry"
    System::Call 'user32::SendMessageTimeoutW(i 0xffff, i 0x1A, i 0, w "Environment", i 2, i 5000, *i .r3)'
nexus_path_skip:

    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS"
    DeleteRegKey HKCU "Software\NEXUS"
    RMDir "$INSTDIR"

    IfSilent uninstall_done
    MessageBox MB_ICONINFORMATION \
        "NEXUS was removed. Models and settings in $LOCALAPPDATA\NEXUS are preserved."
uninstall_done:
SectionEnd
