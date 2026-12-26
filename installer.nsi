; Study Timer installer (NSIS) - instala só para o usuário atual,
; sem pedir senha de administrador.
Unicode True
RequestExecutionLevel user
SetCompressor /SOLID lzma

!include "MUI2.nsh"

Name "Study Timer"
OutFile "dist\StudyTimer-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\StudyTimer"
InstallDirRegKey HKCU "Software\StudyTimer" "InstallDir"
BrandingText "© Luiz Felipe Ribeiro"

!define MUI_ICON "src\icon.ico"
!define MUI_UNICON "src\icon.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\StudyTimer.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Open Study Timer now"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "PortugueseBR"

VIProductVersion "1.3.0.0"
VIAddVersionKey "ProductName" "Study Timer"
VIAddVersionKey "FileDescription" "Study Timer installer"
VIAddVersionKey "CompanyName" "Luiz Felipe Ribeiro"
VIAddVersionKey "LegalCopyright" "© Luiz Felipe Ribeiro"
VIAddVersionKey "FileVersion" "1.3.0.0"

Section "Study Timer" SecMain
  SetOutPath "$INSTDIR"
  File "dist\StudyTimer.exe"

  ; atalhos
  CreateShortcut "$DESKTOP\Study Timer.lnk" "$INSTDIR\StudyTimer.exe"
  CreateDirectory "$SMPROGRAMS\Study Timer"
  CreateShortcut "$SMPROGRAMS\Study Timer\Study Timer.lnk" "$INSTDIR\StudyTimer.exe"
  CreateShortcut "$SMPROGRAMS\Study Timer\Uninstall.lnk" "$INSTDIR\Uninstall.exe"

  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKCU "Software\StudyTimer" "InstallDir" "$INSTDIR"

  ; aparece em Configurações > Aplicativos
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer" "DisplayName" "Study Timer"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer" "DisplayVersion" "1.3.0"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer" "Publisher" "Luiz Felipe Ribeiro"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer" "DisplayIcon" "$INSTDIR\StudyTimer.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer" "UninstallString" "$INSTDIR\Uninstall.exe"
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer" "NoRepair" 1
SectionEnd

Section "Uninstall"
  Delete "$INSTDIR\StudyTimer.exe"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$DESKTOP\Study Timer.lnk"
  Delete "$SMPROGRAMS\Study Timer\Study Timer.lnk"
  Delete "$SMPROGRAMS\Study Timer\Uninstall.lnk"
  RMDir "$SMPROGRAMS\Study Timer"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\StudyTimer"
  DeleteRegKey HKCU "Software\StudyTimer"
  ; o estado salvo em %APPDATA%\Cronometro é mantido de propósito:
  ; reinstalar não apaga tempo, voltas nem tema.
SectionEnd
