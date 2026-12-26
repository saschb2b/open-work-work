; installer.nsi - Open-Work-Work-<version>-Setup.exe, the Windows download (docs/windows-build.md#installer).
;
; Installs for the current user without an administrator prompt into %LOCALAPPDATA%\Programs\Open Work Work, where the
; game's own updater can replace its files (docs/updates.md); adds Start menu and desktop shortcuts, an entry in
; Settings > Apps with an uninstaller and the replay's file type. It shows the end-user license (EULA.txt), installs once
; that is accepted and offers to start the game when done; /S installs silently and /D=<folder> (last argument) picks
; another folder.
; dist-scripts/windows/package.sh runs it: makensis -DVERSION=0.2.0 -DVERSION_NUMS=0.2.0.0 -DSOURCE=<release tree>
; -DOUTFILE=<setup.exe> installer.nsi

Unicode true
ManifestDPIAware true
RequestExecutionLevel user
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "LogicLib.nsh"

!define NAME "Open Work Work"
!define EXE "openwarcraft3.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\OpenWorkWork"
; A replay (.owr, common/replay.h) is a file of this type: it has the game's icon, and a double click plays it
; (docs/architecture/replays.md#opening-a-file). HKCU: for this user, as everything here.
!define REPLAY_EXT_KEY "Software\Classes\.owr"
!define REPLAY_TYPE "OpenWorkWork.Replay"
!define REPLAY_TYPE_KEY "Software\Classes\${REPLAY_TYPE}"

Name "${NAME}"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\${NAME}"
InstallDirRegKey HKCU "${UNINST_KEY}" "InstallLocation"
BrandingText "${NAME} ${VERSION}"
ShowInstDetails nevershow
ShowUninstDetails nevershow

VIProductVersion "${VERSION_NUMS}"
VIAddVersionKey "ProductName" "${NAME}"
VIAddVersionKey "FileDescription" "${NAME} Setup"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "MIT License"

!define MUI_ICON "open-work-work.ico"
!define MUI_UNICON "open-work-work.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
!define MUI_FINISHPAGE_LINK "github.com/saschb2b/open-work-work"
!define MUI_FINISHPAGE_LINK_LOCATION "https://github.com/saschb2b/open-work-work"
; The end-user license first: Epic's EOS agreement (3.1c) lets its runtime reach only players bound by one (EULA.txt).
!insertmacro MUI_PAGE_LICENSE "${SOURCE}\licenses\EULA.txt"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; The first is the fallback; Windows' own language picks among them. Warcraft III's locales.
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "German"
!insertmacro MUI_LANGUAGE "French"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "Italian"
!insertmacro MUI_LANGUAGE "Polish"
!insertmacro MUI_LANGUAGE "Russian"
!insertmacro MUI_LANGUAGE "Czech"
!insertmacro MUI_LANGUAGE "Korean"
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "TradChinese"
!insertmacro MUI_LANGUAGE "PortugueseBR"

; The release's files, nothing else: the player's settings, saves and maps live in %APPDATA%\warcraft-3 and stay,
; and so does anything the player put in the folder (screenshots). Install runs it first, so a reinstall or newer
; installer leaves no file of an older release behind.
!macro REMOVE_RELEASE_FILES
    RMDir /r "$INSTDIR\share"
    RMDir /r "$INSTDIR\licenses"
    RMDir /r "$INSTDIR\.oww-update"
    Delete "$INSTDIR\*.dll"
    Delete "$INSTDIR\${EXE}"
    Delete "$INSTDIR\recomplauncher.json"
!macroend

; Explorer reads the file types when it is told that they changed (SHCNE_ASSOCCHANGED), or at the next sign-in.
!macro FILE_TYPES_CHANGED
    System::Call "shell32::SHChangeNotify(i 0x08000000, i 0, i 0, i 0)"
!macroend

Section
    SetOutPath "$INSTDIR"
    ${If} ${FileExists} "$INSTDIR\${EXE}"
        !insertmacro REMOVE_RELEASE_FILES
    ${EndIf}
    File /r "${SOURCE}\*"
    WriteUninstaller "$INSTDIR\uninstall.exe"
    CreateShortcut "$SMPROGRAMS\${NAME}.lnk" "$INSTDIR\${EXE}"
    CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\${EXE}"
    WriteRegStr HKCU "${REPLAY_TYPE_KEY}" "" "${NAME} replay"
    WriteRegStr HKCU "${REPLAY_TYPE_KEY}\DefaultIcon" "" '"$INSTDIR\${EXE}",0'
    WriteRegStr HKCU "${REPLAY_TYPE_KEY}\shell\open\command" "" '"$INSTDIR\${EXE}" "%1"'
    WriteRegStr HKCU "${REPLAY_EXT_KEY}" "" "${REPLAY_TYPE}"
    WriteRegStr HKCU "${REPLAY_EXT_KEY}\OpenWithProgids" "${REPLAY_TYPE}" ""
    !insertmacro FILE_TYPES_CHANGED
    ; No DisplayVersion: the game updates itself in place, and the entry would keep the installer's version.
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${NAME}"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${EXE}"
    WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${NAME}"
    WriteRegStr HKCU "${UNINST_KEY}" "URLInfoAbout" "https://github.com/saschb2b/open-work-work"
    WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
    Delete "$SMPROGRAMS\${NAME}.lnk"
    Delete "$DESKTOP\${NAME}.lnk"
    !insertmacro REMOVE_RELEASE_FILES
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "${UNINST_KEY}"
    ; The file type goes too; .owr stays with another program the player has given it to since.
    DeleteRegKey HKCU "${REPLAY_TYPE_KEY}"
    DeleteRegValue HKCU "${REPLAY_EXT_KEY}\OpenWithProgids" "${REPLAY_TYPE}"
    DeleteRegKey /ifempty HKCU "${REPLAY_EXT_KEY}\OpenWithProgids"
    ReadRegStr $0 HKCU "${REPLAY_EXT_KEY}" ""
    ${If} $0 == "${REPLAY_TYPE}"
        DeleteRegValue HKCU "${REPLAY_EXT_KEY}" ""
    ${EndIf}
    DeleteRegKey /ifempty HKCU "${REPLAY_EXT_KEY}"
    !insertmacro FILE_TYPES_CHANGED
SectionEnd
