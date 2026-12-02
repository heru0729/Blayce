!include "MUI2.nsh"
!include "LogicLib.nsh"

!define APPNAME "NEXUS"
!define VERSION "1.0.0-rc.8"
!define PUBLISHER "NEXUS Project"
!define STAGE "..\dist\stage"

Name "${APPNAME} ${VERSION}"
OutFile "..\dist\NEXUS-${VERSION}-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\NEXUS"
InstallDirRegKey HKCU "Software\NEXUS" "InstallDir"
RequestExecutionLevel user
Unicode True
SetCompressor /SOLID lzma

VIProductVersion "1.0.0.8"
VIAddVersionKey "ProductName" "NEXUS"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "NEXUS local LLM platform installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "NEXUS Project"

!define MUI_ABORTWARNING
!define MUI_ICON "..\hub\nexus.ico"
!define MUI_UNICON "..\hub\nexus.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\NEXUSHub.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Launch NEXUS Hub"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "NEXUS Hub and Runtime (required)" SEC_CORE
    SectionIn RO
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    File /r "${STAGE}\*.*"

    CreateDirectory "$SMPROGRAMS\NEXUS"
    CreateShortcut "$SMPROGRAMS\NEXUS\NEXUS Hub.lnk" "$INSTDIR\NEXUSHub.exe"
    CreateShortcut "$SMPROGRAMS\NEXUS\NEXUS CLI.lnk" "$INSTDIR\nexus.exe"
    CreateShortcut "$SMPROGRAMS\NEXUS\Uninstall NEXUS.lnk" "$INSTDIR\Uninstall.exe"

    WriteUninstaller "$INSTDIR\Uninstall.exe"

    WriteRegStr HKCU "Software\NEXUS" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "DisplayName" "NEXUS"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "Publisher" "${PUBLISHER}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS" \
        "DisplayIcon" "$INSTDIR\NEXUSHub.exe"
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
    CreateShortcut "$DESKTOP\NEXUS Hub.lnk" "$INSTDIR\NEXUSHub.exe"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
!insertmacro MUI_DESCRIPTION_TEXT ${SEC_CORE} \
    "NEXUS Hub, nexus CLI, Runtime DLLs and documentation."
!insertmacro MUI_DESCRIPTION_TEXT ${SEC_DESKTOP} \
    "Create a NEXUS Hub shortcut on the desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
    SetShellVarContext current

    Delete "$SMPROGRAMS\NEXUS\NEXUS Hub.lnk"
    Delete "$SMPROGRAMS\NEXUS\NEXUS CLI.lnk"
    Delete "$SMPROGRAMS\NEXUS\Uninstall NEXUS.lnk"
    RMDir "$SMPROGRAMS\NEXUS"
    Delete "$DESKTOP\NEXUS Hub.lnk"

    RMDir /r "$INSTDIR\docs"
    Delete "$INSTDIR\NEXUSHub.exe"
    Delete "$INSTDIR\nexus.exe"
    Delete "$INSTDIR\nexus-server.exe"
    Delete "$INSTDIR\Uninstall.exe"
    Delete "$INSTDIR\README.md"
    Delete "$INSTDIR\LICENSE"
    Delete "$INSTDIR\LICENSES.md"
    Delete "$INSTDIR\verify-offline.ps1"
    Delete "$INSTDIR\libstdc++-6.dll"
    Delete "$INSTDIR\libgcc_s_seh-1.dll"
    Delete "$INSTDIR\libwinpthread-1.dll"

    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NEXUS"
    DeleteRegKey HKCU "Software\NEXUS"
    RMDir "$INSTDIR"

    IfSilent uninstall_done
    MessageBox MB_ICONINFORMATION \
        "NEXUS was removed. Models and settings in $LOCALAPPDATA\NEXUS are preserved."
uninstall_done:
SectionEnd
