@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
REM -------------------------------------------------------------------------
set "MSC_PATH=c:\Program Files (x86)\Microsoft Visual Studio 10.0\VC\"
set "GIT_PATH=c:\Program Files\Git"
REM -------------------------------------------------------------------------
set "PATH=%GIT_PATH%\bin;%GIT_PATH%\usr\bin;%PATH%"
call "%MSC_PATH%\vcvarsall.bat" x86
if "%VCINSTALLDIR%"=="" (
	pause
	exit
)
REM -------------------------------------------------------------------------
set "ISO_DATE="
if not exist "%CD%\Contrib\StdUtils\utils\Date.exe" GOTO:EOF
for /F "tokens=1,2 delims=:" %%a in ('"%CD%\Contrib\StdUtils\utils\Date.exe" +ISODATE:%%Y-%%m-%%d') do (
	if "%%a"=="ISODATE" set "ISO_DATE=%%b"
)
if "%ISO_DATE%"=="" (
	pause
	exit
)
REM -------------------------------------------------------------------------
if exist "%CD%\StdUtils.%ISO_DATE%.zip" (
	attrib -r "%CD%\StdUtils.%ISO_DATE%.zip"
	del "%CD%\StdUtils.%ISO_DATE%.zip"
)
if exist "%CD%\StdUtils.%ISO_DATE%.zip" (
	pause
	exit
)
REM -------------------------------------------------------------------------
set "CONFIG_NAMES=ANSI,Unicode,Tiny"
for %%c in (%CONFIG_NAMES%) do (
	for %%t in (Clean,Rebuild,Build) do (
		MSBuild.exe /property:Configuration=Release_%%c /property:Platform=Win32 /target:%%t /verbosity:normal "%CD%\Contrib\StdUtils\StdUtils.sln"
		if not "!ERRORLEVEL!"=="0" (
			pause
			exit
		)
	)
)
call "%CD%\Docs\StdUtils\minify.cmd"
REM -------------------------------------------------------------------------
set "PACK_PATH=%TMP%\~%RANDOM%%RANDOM%.tmp"
mkdir "%PACK_PATH%"
for %%k in (Plugins,Include) do (
	mkdir "%PACK_PATH%\%%k"
)
for %%k in (Examples,Docs,Contrib) do (
	mkdir "%PACK_PATH%\%%k"
	mkdir "%PACK_PATH%\%%k\StdUtils"
)
for %%c in (%CONFIG_NAMES%) do (
	mkdir "%PACK_PATH%\Plugins\%%c"
	copy /Y "%CD%\Plugins\Release_%%c\*.dll" "%PACK_PATH%\Plugins\%%c"
)
copy /Y "%CD%\Include\*.nsh"               "%PACK_PATH%\Include"
copy /Y "%CD%\Examples\StdUtils\*.nsi"     "%PACK_PATH%\Examples\StdUtils"
copy /Y "%CD%\Docs\StdUtils\StdUtils.html" "%PACK_PATH%\Docs\StdUtils"
copy /Y "%CD%\*.txt"                       "%PACK_PATH%"
REM -------------------------------------------------------------------------
set GIT_REVISION=
for /f "usebackq delims=" %%a in (`git describe --long --always --dirty --broken `) do (
	set "GIT_REVISION=%%~a"
)
git.exe archive --verbose --output "%PACK_PATH%\Contrib\StdUtils\StdUtils.%ISO_DATE%.Sources.tar" HEAD
REM -------------------------------------------------------------------------
echo StdUtils plug-in for NSIS, %GIT_REVISION%>               "%PACK_PATH%\BUILD_TAG.txt"
echo Copyright (C) 2004-2026 LoRd_MuldeR ^<MuldeR2@GMX.de^>>> "%PACK_PATH%\BUILD_TAG.txt"
echo.>>                                                       "%PACK_PATH%\BUILD_TAG.txt"
echo Built on %DATE%, at %TIME%.>>                            "%PACK_PATH%\BUILD_TAG.txt"
REM -------------------------------------------------------------------------
set "ZIP_OUTFILE=%CD%\StdUtils.%ISO_DATE%.zip"
set "ZIP_PROGRAM=%CD%\Contrib\StdUtils\utils\Zip.exe"
del /F "%ZIP_OUTFILE%" 2> NUL
pushd "%PACK_PATH%"
"%ZIP_PROGRAM%" -r -9 -z "%ZIP_OUTFILE%" "*.*" < "%PACK_PATH%\BUILD_TAG.txt"
popd
attrib +R "%ZIP_OUTFILE%"
rmdir /Q /S "%PACK_PATH%"
REM -------------------------------------------------------------------------
pause
