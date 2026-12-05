Unicode true
Name "HOP RT"
OutFile "..\dist\HOP-RT-arm32-Setup.exe"
RequestExecutionLevel user
SetCompressor zlib
Icon "hop.ico"
InstallDir "$LOCALAPPDATA\Programs\HOP RT"
ShowInstDetails show
ShowUninstDetails show
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
LoadLanguageFile "${NSISDIR}\Contrib\Language files\Korean.nlf"
LoadLanguageFile "${NSISDIR}\Contrib\Language files\English.nlf"
!define REMOVEKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\HOP RT Win32"
!define PROGID "HOPRT.Setup.Document"

Section
  SetShellVarContext current
  ; Each setup uses its own new directory on the destination volume. Move
  ; it into place only after all files and the uninstaller exist.
  IfFileExists "$INSTDIR\*.*" existing
  CreateDirectory "$LOCALAPPDATA\Programs"
  GetTempFileName $0 "$LOCALAPPDATA\Programs"
  IfErrors failed
  Delete "$0"
  SetOutPath "$0"
  File "..\dist\HOP.exe"
  File "..\dist\LICENSES.txt"
  SetOutPath "$0\fonts"
  File "..\dist\fonts\NotoSansKR-Regular.ttf"
  WriteUninstaller "$0\Uninstall.exe"
  IfErrors staging_failed
  SetOutPath "$LOCALAPPDATA\Programs"
  Rename "$0" "$INSTDIR"
  IfErrors staging_failed

  WriteRegStr HKCU "${REMOVEKEY}" "DisplayName" "HOP RT (ARM32)"
  WriteRegStr HKCU "${REMOVEKEY}" "DisplayVersion" "0.1.0"
  WriteRegStr HKCU "${REMOVEKEY}" "Publisher" "HOP RT"
  WriteRegStr HKCU "${REMOVEKEY}" "DisplayIcon" "$INSTDIR\HOP.exe,0"
  WriteRegStr HKCU "${REMOVEKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${REMOVEKEY}" "UninstallString" '$\"$INSTDIR\Uninstall.exe$\"'
  WriteRegStr HKCU "Software\Classes\${PROGID}" "" "HOP RT document"
  WriteRegStr HKCU "Software\Classes\${PROGID}\DefaultIcon" "" "$INSTDIR\HOP.exe,0"
  WriteRegStr HKCU "Software\Classes\${PROGID}\shell\open\command" "" '$\"$INSTDIR\HOP.exe$\" $\"%1$\"'
  WriteRegStr HKCU "Software\Classes\.hwp\OpenWithProgids" "${PROGID}" ""
  WriteRegStr HKCU "Software\Classes\.hwpx\OpenWithProgids" "${PROGID}" ""
  SetOutPath "$INSTDIR"
  CreateDirectory "$SMPROGRAMS"
  CreateShortCut "$SMPROGRAMS\HOP RT (ARM32).lnk" "$INSTDIR\HOP.exe"
  IfFileExists "$SMPROGRAMS\HOP RT (ARM32).lnk" done
  ; Some reduced ARM images have the Start menu folder but no ShellLink
  ; COM registration. A standard environment-target link works there.
  SetOutPath "$SMPROGRAMS"
  StrCpy $1 "$INSTDIR\HOP.exe"
  StrLen $2 $1
  StrCmp "$INSTDIR" "$LOCALAPPDATA\Programs\HOP RT" write_link
  IntCmpU $2 260 done write_link done
write_link:
  File "/oname=HOP RT (ARM32).lnk" "${LINK_TEMPLATE}"
  StrCmp "$INSTDIR" "$LOCALAPPDATA\Programs\HOP RT" done
  FileOpen $3 "$SMPROGRAMS\HOP RT (ARM32).lnk" a
  IfErrors done
  ; Replace the template's environment target with the custom Unicode path.
  FileSeek $3 84 SET
  FileWriteByte $3 0
  FileSeek $3 344 SET
  FileWriteUTF16LE $3 "$1"
  FileWriteWord $3 0
  FileClose $3
  Goto done
existing:
  DetailPrint "HOP RT가 이미 설치되어 있습니다."
  MessageBox MB_OK "HOP RT가 이미 설치되어 있습니다. 다시 설치하려면 기존 설치를 먼저 제거하세요." /SD IDOK
  SetErrorLevel 1638
  Quit
staging_failed:
  Delete "$0\HOP.exe"
  Delete "$0\LICENSES.txt"
  Delete "$0\fonts\NotoSansKR-Regular.ttf"
  Delete "$0\Uninstall.exe"
  RMDir "$0\fonts"
  RMDir "$0"
failed:
  SetErrorLevel 1603
  Abort "HOP RT 설치에 실패했습니다."
done:
SectionEnd

Section "Uninstall"
  SetShellVarContext current
  ClearErrors
  Delete "$INSTDIR\HOP.exe"
  IfErrors in_use
  Delete "$SMPROGRAMS\HOP RT (ARM32).lnk"
  DeleteRegValue HKCU "Software\Classes\.hwp\OpenWithProgids" "${PROGID}"
  DeleteRegValue HKCU "Software\Classes\.hwpx\OpenWithProgids" "${PROGID}"
  DeleteRegKey HKCU "Software\Classes\${PROGID}"
  DeleteRegKey HKCU "${REMOVEKEY}"
  Delete "$INSTDIR\fonts\NotoSansKR-Regular.ttf"
  Delete "$INSTDIR\LICENSES.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR\fonts"
  RMDir "$INSTDIR"
  Goto done
in_use:
  SetErrorLevel 1603
  Abort "HOP RT를 닫은 뒤 다시 시도하세요."
done:
SectionEnd
