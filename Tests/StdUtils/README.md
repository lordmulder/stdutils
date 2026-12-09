# StdUtils Windows tests

`ParameterParserOwnership.vcxproj` builds ANSI and Unicode unit harnesses. The harness includes the parser source so it can supply a fake CRT argument table, count attempted frees, simulate `__getmainargs` failure, exercise parser edge cases, and synchronize readers with cleanup execution.

`ParameterParserRuntime.vcxproj` builds a Win32 host in ANSI and Unicode modes. It loads a real `StdUtils.dll`, invokes the exported `ParameterCnt` function through the NSIS plugin ABI, then explicitly calls `FreeLibrary`. The output stack node is released with `GlobalFree`, matching NSIS `pluginapi.c` (`pushstring` uses `GlobalAlloc(GPTR, ...)`; `popstring` uses `GlobalFree`). It validates MSVCRT’s exported argument table and confirms that unload/reload behavior is observable. Use a candidate DLL path as the first argument and an installer-style switch as the second.

Build and run with the configured v141 toolset:

```powershell
$msbuild = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe'
& $msbuild Tests\StdUtils\ParameterParserRuntime.vcxproj /m /t:Build `
  /p:Configuration=Release_Unicode /p:Platform=Win32 `
  /p:PlatformToolset=v141 /p:WindowsTargetPlatformVersion=10.0.20348.0
& "$env:TEMP\StdUtils-ParameterParserRuntime\Release_Unicode\ParameterParserRuntime.exe" `
  C:\path\to\Unicode\StdUtils.dll /probe=value
```

Repeat with `Configuration=Release_ANSI` and the ANSI DLL. The standalone host is a focused runtime test; it does not replace running the NSIS script examples.

`ProcessTerminationCleanup.vcxproj` builds ANSI and Unicode probes that create a live timer, then either terminate the process or explicitly unload StdUtils. The probe hooks the relevant `MessageBoxA/W` import so it records cleanup behavior without showing a dialog. On process termination, the candidate should exit 0 without a marker; the pre-guard reference should create one. With the optional third argument `freelibrary`, both builds should create the marker because explicit unload still runs cleanup. This checks the `lpvReserved` branch independently of parser ownership.
