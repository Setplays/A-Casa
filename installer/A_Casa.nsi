Unicode true
!include "MUI2.nsh"
!include "x64.nsh"

Name "A Casa"
!ifndef GAME_EXE
  !define GAME_EXE "../a_casa.exe"
!endif
!ifndef FREEGLUT_LICENSE
  !error "Informe FREEGLUT_LICENSE com o caminho da licenca do FreeGLUT."
!endif
!ifndef SETUP_EXE
  !define SETUP_EXE "../A_Casa_Setup.exe"
!endif
OutFile "${SETUP_EXE}"
InstallDir "$LOCALAPPDATA\Programs\A Casa"
InstallDirRegKey HKCU "Software\A Casa" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma

!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\a_casa.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Abrir A Casa"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "PortugueseBR"

Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_OK|MB_ICONSTOP "A Casa requer Windows de 64 bits."
        Abort
    ${EndIf}
FunctionEnd

Section "A Casa"
    SetOutPath "$INSTDIR"
    File /oname=a_casa.exe "${GAME_EXE}"
    File /oname=Licenca_FreeGLUT.txt "${FREEGLUT_LICENSE}"
    WriteUninstaller "$INSTDIR\Desinstalar.exe"
    WriteRegStr HKCU "Software\A Casa" "InstallDir" "$INSTDIR"
    CreateDirectory "$SMPROGRAMS\A Casa"
    CreateShortCut "$SMPROGRAMS\A Casa\A Casa.lnk" "$INSTDIR\a_casa.exe"
    CreateShortCut "$DESKTOP\A Casa.lnk" "$INSTDIR\a_casa.exe"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\A Casa" "DisplayVersion" "0.0.2"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\A Casa" "DisplayName" "A Casa"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\A Casa" "UninstallString" '"$INSTDIR\Desinstalar.exe"'
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\A Casa" "InstallLocation" "$INSTDIR"
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\A Casa" "NoModify" 1
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\A Casa" "NoRepair" 1
SectionEnd

Section "Uninstall"
    Delete "$SMPROGRAMS\A Casa\A Casa.lnk"
    RMDir "$SMPROGRAMS\A Casa"
    Delete "$DESKTOP\A Casa.lnk"
    Delete "$INSTDIR\a_casa.exe"
    Delete "$INSTDIR\Licenca_FreeGLUT.txt"
    Delete "$INSTDIR\Desinstalar.exe"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\A Casa"
    DeleteRegKey HKCU "Software\A Casa"
SectionEnd
