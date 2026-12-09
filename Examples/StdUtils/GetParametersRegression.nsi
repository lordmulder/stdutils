#################################################################################
# StdUtils command-line parameter regression test
#################################################################################

!ifndef STDUTILS_PLUGIN_DIR
	!ifdef NSIS_UNICODE
		!define STDUTILS_PLUGIN_DIR "..\..\Plugins\Release_Unicode"
	!else
		!define STDUTILS_PLUGIN_DIR "..\..\Plugins\Release_ANSI"
	!endif
!endif

!ifndef STDUTILS_INCLUDE_DIR
	!define STDUTILS_INCLUDE_DIR "..\..\Include"
!endif

!ifndef STDUTILS_TEST_OUTFILE
	!define STDUTILS_TEST_OUTFILE "GetParametersRegression.exe"
!endif

!addplugindir "${STDUTILS_PLUGIN_DIR}"
!addincludedir "${STDUTILS_INCLUDE_DIR}"
!include "StdUtils.nsh"

OutFile "${STDUTILS_TEST_OUTFILE}"
SilentInstall silent
RequestExecutionLevel user

Section
	# These calls intentionally omit /NOUNLOAD so each one detaches the plug-in.
	Push "probe"
	StdUtils::TestParameter
	Pop $R0
	StrCmp $R0 "true" 0 fail

	Push "probe"
	Push "missing"
	StdUtils::GetParameter
	Pop $R0
	StrCmp $R0 "value" 0 fail

	Push "double"
	Push "missing"
	StdUtils::GetParameter
	Pop $R0
	StrCmp $R0 "a=b" 0 fail

	Push "empty"
	Push "missing"
	StdUtils::GetParameter
	Pop $R0
	StrCmp $R0 "" 0 fail

	Push "flag"
	StdUtils::TestParameter
	Pop $R0
	StrCmp $R0 "true" 0 fail

	Push "bad=name"
	StdUtils::TestParameter
	Pop $R0
	StrCmp $R0 "false" 0 fail

	StdUtils::ParameterCnt
	Pop $R0
	IntCmp $R0 5 0 fail fail

	Push 0
	StdUtils::ParameterStr
	Pop $R0
	StrCmp $R0 "/probe=value" 0 fail

	Push 1
	StdUtils::ParameterStr
	Pop $R0
	StrCmp $R0 "/probe=second" 0 fail

	Push 2
	StdUtils::ParameterStr
	Pop $R0
	StrCmp $R0 "--double=a=b" 0 fail

	Push 4
	StdUtils::ParameterStr
	Pop $R0
	StrCmp $R0 "/flag" 0 fail

	Push 0
	StdUtils::GetAllParameters
	Pop $R0
	StrCmp $R0 "" fail

	SetErrorLevel 0
	Goto done

fail:
	SetErrorLevel 1
	Abort

done:
SectionEnd
