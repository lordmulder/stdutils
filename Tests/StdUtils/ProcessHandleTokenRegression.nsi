!addincludedir "..\..\Include"
!addplugindir "..\..\Plugins\Release_Unicode"
!include "StdUtils.nsh"

OutFile "ProcessHandleTokenRegression.exe"
RequestExecutionLevel user
SilentInstall silent

!macro AssertEqual actual expected label
  StrCmp `${actual}` `${expected}` +5 0
  FileOpen $R9 "$TEMP\StdUtils-ProcessHandleTokenRegression.fail" w
  FileWrite $R9 "${label}"
  FileClose $R9
  Abort "${label}"
!macroend

Section
  Delete "$TEMP\StdUtils-ProcessHandleTokenRegression.ok"
  Delete "$TEMP\StdUtils-ProcessHandleTokenRegression.fail"

  ${StdUtils.ExecShellWaitEx} $R0 $R1 "$SYSDIR\cmd.exe" "open" "/c exit 42"
  !insertmacro AssertEqual "$R0" "ok" "ShellExecuteEx failed to return a process handle"
  StrCpy $R2 $R1 6
  !insertmacro AssertEqual "$R2" "hProc:" "process handle token prefix changed"
  StrLen $R2 $R1
  IntCmp $R2 14 token_length_ok token_length_fail token_length_fail
token_length_fail:
  Abort "x86 process handle token must remain hProc plus eight hex digits"
token_length_ok:
  ${StdUtils.WaitForProcEx} $R3 $R1
  !insertmacro AssertEqual "$R3" "42" "process handle token round trip returned wrong exit code"

  ${StdUtils.WaitForProcEx} $R3 "invalid"
  !insertmacro AssertEqual "$R3" "error" "malformed process token must fail"
  ${StdUtils.WaitForProcEx} $R3 "hProc:"
  !insertmacro AssertEqual "$R3" "error" "truncated process token must fail"
  ${StdUtils.WaitForProcEx} $R3 "hProc:00000000"
  !insertmacro AssertEqual "$R3" "error" "null process handle must fail"

  FileOpen $R4 "$TEMP\StdUtils-ProcessHandleTokenRegression.ok" w
  FileWrite $R4 "PASS"
  FileClose $R4
SectionEnd
