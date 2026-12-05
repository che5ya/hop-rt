Unicode true
Name "HOP Studio RT"
OutFile "${OUTPUT}"
Icon "..\win32\hop.ico"
RequestExecutionLevel user
SetCompressor zlib
InstallDir "$LOCALAPPDATA\Programs\HOP Studio RT"
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
LoadLanguageFile "${NSISDIR}\Contrib\Language files\Korean.nlf"
LoadLanguageFile "${NSISDIR}\Contrib\Language files\English.nlf"

!define REMOVE "Software\Microsoft\Windows\CurrentVersion\Uninstall\HOP Studio RT"
!define DOC "Software\Classes\HOPRT.Studio.Document"

Section
  SetShellVarContext current
  IfFileExists "$INSTDIR\*.*" existing
  CreateDirectory "$LOCALAPPDATA\Programs"
  GetTempFileName $0 "$LOCALAPPDATA\Programs"
  IfErrors failed
  Delete "$0"
  ClearErrors
  !include "${INSTALL_FILES}"
  IfErrors rollback
  WriteUninstaller "$0\Uninstall.exe"
  IfErrors rollback
  SetOutPath "$LOCALAPPDATA\Programs"
  Rename "$0" "$INSTDIR"
  IfErrors rollback
  WriteRegStr HKCU "${REMOVE}" "DisplayName" "HOP Studio RT (ARM32)"
  WriteRegStr HKCU "${REMOVE}" "DisplayVersion" "0.5.6-rt.3"
  WriteRegStr HKCU "${REMOVE}" "DisplayIcon" "$INSTDIR\HOP.exe,0"
  WriteRegStr HKCU "${REMOVE}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${REMOVE}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${DOC}" "" "HOP Studio document"
  WriteRegStr HKCU "${DOC}\DefaultIcon" "" "$INSTDIR\HOP.exe,0"
  WriteRegStr HKCU "${DOC}\shell\open\command" "" '"$INSTDIR\HOP.exe" "%1"'
  WriteRegStr HKCU "Software\Classes\.hwp\OpenWithProgids" "HOPRT.Studio.Document" ""
  WriteRegStr HKCU "Software\Classes\.hwpx\OpenWithProgids" "HOPRT.Studio.Document" ""
  CreateDirectory "$SMPROGRAMS"
  CreateShortCut "$SMPROGRAMS\HOP Studio RT.lnk" "$INSTDIR\HOP.exe"
  IfFileExists "$SMPROGRAMS\HOP Studio RT.lnk" done
  SetOutPath "$SMPROGRAMS"
  File "/oname=HOP Studio RT.lnk" "${LINK_TEMPLATE}"
  Goto done
existing:
  MessageBox MB_OK "기존 HOP Studio RT를 먼저 제거한 뒤 설치하세요." /SD IDOK
  SetErrorLevel 1638
  Quit
rollback:
  SetOutPath "$LOCALAPPDATA\Programs"
  ; $0 is this installer's unique, unpublished staging directory.
  RMDir /r "$0"
failed:
  SetErrorLevel 1603
  Abort "HOP Studio RT 설치에 실패했습니다."
done:
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  ClearErrors
  Delete "$INSTDIR\HOP.exe"
  IfErrors in_use
  !include "${REMOVE_FILES}"
  Delete "$SMPROGRAMS\HOP Studio RT.lnk"
  DeleteRegValue HKCU "Software\Classes\.hwp\OpenWithProgids" "HOPRT.Studio.Document"
  DeleteRegValue HKCU "Software\Classes\.hwpx\OpenWithProgids" "HOPRT.Studio.Document"
  DeleteRegKey HKCU "${DOC}"
  DeleteRegKey HKCU "${REMOVE}"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Goto done
in_use:
  SetErrorLevel 1603
  Abort "HOP Studio RT를 닫은 뒤 제거하세요."
done:
SectionEnd
