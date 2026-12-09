; Установщик Strike Lite (NSIS, Unicode, Modern UI 2). Собирается и на Linux: sudo apt install nsis
; Вызов:  makensis -DVERSION=0.9.0 -DSTAGE=/абс/путь/к/папке/с/игрой -DICON=/абс/путь/icon.ico -DOUTFILE=/абс/путь/setup.exe installer.nsi
; Тихая установка: setup.exe /S   (с выбором папки: /S /D=C:\Games\StrikeLite)
Unicode True
!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!ifndef STAGE
  !error "Укажите -DSTAGE=путь к папке с файлами игры"
!endif
!ifndef ICON
  !error "Укажите -DICON=путь к icon.ico"
!endif
!ifndef OUTFILE
  !define OUTFILE "StrikeLite-setup.exe"
!endif
!define APPNAME "Strike Lite"
!define EXENAME "StrikeLite.exe"
!define REGKEY "Software\StrikeLite"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\StrikeLite"

!include "MUI2.nsh"
!include "x64.nsh"

Name "${APPNAME} ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "$PROGRAMFILES64\${APPNAME}"
InstallDirRegKey HKLM "${REGKEY}" "InstallDir"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "${APPNAME} ${VERSION}"

VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${APPNAME}"
VIAddVersionKey "FileDescription" "${APPNAME} installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXENAME}"
!define MUI_LANGDLL_REGISTRY_ROOT HKLM
!define MUI_LANGDLL_REGISTRY_KEY "${REGKEY}"
!define MUI_LANGDLL_REGISTRY_VALUENAME "Language"

!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"

LangString NameMain    ${LANG_ENGLISH} "Strike Lite (required)"
LangString NameMain    ${LANG_RUSSIAN} "Strike Lite (обязательно)"
LangString NameDesktop ${LANG_ENGLISH} "Desktop shortcut"
LangString NameDesktop ${LANG_RUSSIAN} "Ярлык на рабочем столе"
LangString AskData     ${LANG_ENGLISH} "Also delete settings and logs?"
LangString AskData     ${LANG_RUSSIAN} "Удалить также настройки и логи?"

Function .onInit
  SetRegView 64
  !insertmacro MUI_LANGDLL_DISPLAY          ; в тихом режиме (/S) не показывается
FunctionEnd

Section "!$(NameMain)" SecMain
  SectionIn RO
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  File /r "${STAGE}\*.*"
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  CreateDirectory "$SMPROGRAMS\${APPNAME}"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk" "$INSTDIR\${EXENAME}" "" "$INSTDIR\${EXENAME}" 0
  CreateShortcut "$SMPROGRAMS\${APPNAME}\Uninstall.lnk" "$INSTDIR\Uninstall.exe"

  WriteRegStr HKLM "${REGKEY}" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayName" "${APPNAME}"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNINSTKEY}" "DisplayIcon" "$INSTDIR\${EXENAME}"
  WriteRegStr HKLM "${UNINSTKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${UNINSTKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegStr HKLM "${UNINSTKEY}" "Publisher" "${APPNAME}"
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTKEY}" "NoRepair" 1
SectionEnd

Section "$(NameDesktop)" SecDesktop
  SetOutPath "$INSTDIR"
  SetShellVarContext all
  CreateShortcut "$DESKTOP\${APPNAME}.lnk" "$INSTDIR\${EXENAME}" "" "$INSTDIR\${EXENAME}" 0
SectionEnd

Function un.onInit
  SetRegView 64
FunctionEnd

Section "Uninstall"
  ; Удаляем только свои файлы (не RMDir /r на всю папку: пользователь мог выбрать общий каталог)
  Delete "$INSTDIR\${EXENAME}"
  Delete "$INSTDIR\icon.png"
  Delete "$INSTDIR\README.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir /r "$INSTDIR\assets"
  RMDir "$INSTDIR"

  SetShellVarContext all
  Delete "$DESKTOP\${APPNAME}.lnk"
  Delete "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk"
  Delete "$SMPROGRAMS\${APPNAME}\Uninstall.lnk"
  RMDir "$SMPROGRAMS\${APPNAME}"

  SetShellVarContext current
  MessageBox MB_YESNO|MB_ICONQUESTION "$(AskData)" /SD IDNO IDNO keepdata
    RMDir /r "$APPDATA\StrikeLite"
    RMDir /r "$LOCALAPPDATA\StrikeLite"
  keepdata:
  DeleteRegKey HKLM "${UNINSTKEY}"
  DeleteRegKey HKLM "${REGKEY}"
SectionEnd
