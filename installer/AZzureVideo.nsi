Unicode true
; zlib : installeur un peu plus gros mais beaucoup plus rapide à décompresser
SetCompressor zlib
!include x64.nsh
Name "AZzureVideo"
OutFile "../dist/AZzureVideo-Setup-${ARCH}.exe"
InstallDir "$PROGRAMFILES64\AZzureVideo"
RequestExecutionLevel admin
Icon "../res/app.ico"
UninstallIcon "../res/app.ico"
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define UN "Software\Microsoft\Windows\CurrentVersion\Uninstall\AZzureVideo"
Function .onInit
  SetRegView 64
  SetShellVarContext all
FunctionEnd
Section
  SetOutPath $INSTDIR
  File "/oname=AZzureVideo.exe" "../build/${ARCH}/AZzureVideo.exe"
  File "../build/${ARCH}/libmpv-2.dll"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  CreateShortcut "$SMPROGRAMS\AZzureVideo.lnk" "$INSTDIR\AZzureVideo.exe"
  CreateShortcut "$DESKTOP\AZzureVideo.lnk" "$INSTDIR\AZzureVideo.exe"
  WriteRegStr HKLM "Software\Classes\Applications\AZzureVideo.exe\shell\open\command" "" '"$INSTDIR\AZzureVideo.exe" "%1"'
  WriteRegStr HKLM "${UN}" "DisplayName" "AZzureVideo"
  WriteRegStr HKLM "${UN}" "DisplayVersion" "1.0.0"
  WriteRegStr HKLM "${UN}" "Publisher" "AZzure"
  WriteRegStr HKLM "${UN}" "DisplayIcon" "$INSTDIR\AZzureVideo.exe"
  WriteRegStr HKLM "${UN}" "UninstallString" '"$INSTDIR\uninstall.exe"'
SectionEnd
Function un.onInit
  SetRegView 64
  SetShellVarContext all
FunctionEnd
Section Uninstall
  Delete "$INSTDIR\AZzureVideo.exe"
  Delete "$INSTDIR\libmpv-2.dll"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\AZzureVideo.lnk"
  Delete "$DESKTOP\AZzureVideo.lnk"
  DeleteRegKey HKLM "Software\Classes\Applications\AZzureVideo.exe"
  DeleteRegKey HKLM "${UN}"
SectionEnd
