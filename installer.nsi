; Instalador do Cronômetro (NSIS) - instala só para o usuário atual,
; sem pedir senha de administrador.
Unicode True
RequestExecutionLevel user
SetCompressor /SOLID lzma

!include "MUI2.nsh"

Name "Cronômetro"
OutFile "dist\Cronometro-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Cronometro"
InstallDirRegKey HKCU "Software\Cronometro" "InstallDir"
BrandingText "© Luiz Felipe Ribeiro"

!define MUI_ICON "src\icon.ico"
!define MUI_UNICON "src\icon.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\Cronometro.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Abrir o Cronômetro agora"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "PortugueseBR"

VIProductVersion "1.3.0.0"
VIAddVersionKey "ProductName" "Cronômetro"
VIAddVersionKey "FileDescription" "Instalador do Cronômetro"
VIAddVersionKey "CompanyName" "Luiz Felipe Ribeiro"
VIAddVersionKey "LegalCopyright" "© Luiz Felipe Ribeiro"
VIAddVersionKey "FileVersion" "1.3.0.0"

Section "Cronômetro" SecMain
  SetOutPath "$INSTDIR"
  File "dist\Cronometro.exe"

  ; atalhos
  CreateShortcut "$DESKTOP\Cronômetro.lnk" "$INSTDIR\Cronometro.exe"
  CreateDirectory "$SMPROGRAMS\Cronômetro"
  CreateShortcut "$SMPROGRAMS\Cronômetro\Cronômetro.lnk" "$INSTDIR\Cronometro.exe"
  CreateShortcut "$SMPROGRAMS\Cronômetro\Desinstalar.lnk" "$INSTDIR\Desinstalar.exe"

  WriteUninstaller "$INSTDIR\Desinstalar.exe"
  WriteRegStr HKCU "Software\Cronometro" "InstallDir" "$INSTDIR"

  ; aparece em Configurações > Aplicativos
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro" "DisplayName" "Cronômetro"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro" "DisplayVersion" "1.3.0"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro" "Publisher" "Luiz Felipe Ribeiro"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro" "DisplayIcon" "$INSTDIR\Cronometro.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro" "UninstallString" "$INSTDIR\Desinstalar.exe"
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro" "NoModify" 1
  WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro" "NoRepair" 1
SectionEnd

Section "Uninstall"
  Delete "$INSTDIR\Cronometro.exe"
  Delete "$INSTDIR\Desinstalar.exe"
  RMDir "$INSTDIR"
  Delete "$DESKTOP\Cronômetro.lnk"
  Delete "$SMPROGRAMS\Cronômetro\Cronômetro.lnk"
  Delete "$SMPROGRAMS\Cronômetro\Desinstalar.lnk"
  RMDir "$SMPROGRAMS\Cronômetro"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\Cronometro"
  DeleteRegKey HKCU "Software\Cronometro"
  ; o estado salvo em %APPDATA%\Cronometro é mantido de propósito:
  ; reinstalar não apaga tempo, voltas nem tema.
SectionEnd
