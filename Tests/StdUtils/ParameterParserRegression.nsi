!addincludedir "..\..\Include"
!addplugindir "..\..\Plugins\Release_Unicode"
!include "StdUtils.nsh"

OutFile "ParameterParserRegression.exe"
RequestExecutionLevel user
SilentInstall silent

!macro AssertEqual actual expected label
  StrCmp `${actual}` `${expected}` +5 0
  FileOpen $R9 "$TEMP\StdUtils-ParameterParserRegression.fail" w
  FileWrite $R9 "${label}"
  FileClose $R9
  Abort "${label}"
!macroend

Section
  Delete "$TEMP\StdUtils-ParameterParserRegression.ok"
  Delete "$TEMP\StdUtils-ParameterParserRegression.fail"

  ${StdUtils.TestParameter} $R0 "definitely_missing"
  !insertmacro AssertEqual "$R0" "false" "TestParameter missing"
  ${StdUtils.GetParameter} $R0 "definitely_missing" "fallback-value"
  !insertmacro AssertEqual "$R0" "fallback-value" "GetParameter default"

  ${StdUtils.TestParameter} $R0 "empty"
  !insertmacro AssertEqual "$R0" "true" "empty parameter presence"
  ${StdUtils.GetParameter} $R0 "empty" "fallback-value"
  !insertmacro AssertEqual "$R0" "" "empty value distinct from missing"

  ${StdUtils.TestParameter} $R0 "flag"
  !insertmacro AssertEqual "$R0" "true" "flag-only presence"
  ${StdUtils.GetParameter} $R0 "flag" "fallback-value"
  !insertmacro AssertEqual "$R0" "" "flag-only empty value"

  ${StdUtils.GetParameter} $R0 "dup" "fallback-value"
  !insertmacro AssertEqual "$R0" "first" "first duplicate wins"
  ${StdUtils.GetParameter} $R0 "EQ" "fallback-value"
  !insertmacro AssertEqual "$R0" "a=b" "case insensitive name and first equals split"
  ${StdUtils.GetParameter} $R0 "spaced" "fallback-value"
  !insertmacro AssertEqual "$R0" "left side" "quoted value containing spaces"

  ${StdUtils.ParameterCnt} $R0
  StrCmp $R0 "error" 0 +2
  Abort "ParameterCnt returned error"
  IntCmp $R0 1 parameter_count_ok parameter_count_fail parameter_count_ok
parameter_count_fail:
  Abort "ParameterCnt did not include installer arguments"
parameter_count_ok:
  IntOp $R1 $R0 - 1
  ${StdUtils.ParameterStr} $R2 $R1
  !insertmacro AssertEqual "$R2" "" "empty raw argument token"
  ${StdUtils.ParameterStr} $R2 $R0
  !insertmacro AssertEqual "$R2" "error" "ParameterStr count index must fail"
  ${StdUtils.ParameterStr} $R2 -1
  !insertmacro AssertEqual "$R2" "error" "ParameterStr negative index must fail"
  ${StdUtils.ParameterStr} $R2 -2147483648
  !insertmacro AssertEqual "$R2" "error" "ParameterStr INT_MIN index must fail"

  ${StdUtils.GetAllParameters} $R4 0
  StrCmp $R4 "error" 0 +2
  Abort "GetAllParameters returned error"
  StrCmp $R4 "" 0 +2
  Abort "GetAllParameters returned empty with supplied installer arguments"

  ${StdUtils.ParameterStr} $R2 2147483647
  !insertmacro AssertEqual "$R2" "error" "ParameterStr INT_MAX index must fail"

  FileOpen $R3 "$TEMP\StdUtils-ParameterParserRegression.ok" w
  FileWrite $R3 "PASS"
  FileClose $R3
SectionEnd
