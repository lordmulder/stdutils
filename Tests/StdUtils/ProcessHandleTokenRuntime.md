# Process handle token regression

ProcessHandleTokenRuntime exercises ExecShellWaitEx and WaitForProcEx through the actual StdUtils DLL and NSIS plugin ABI. It starts cmd.exe with a fixed exit code, checks the existing x86 hProc:XXXXXXXX token format, waits for the process, and checks the returned exit code.

The test also sends malformed, truncated, and null-handle tokens and requires the documented error response. It builds in ANSI and Unicode and uses a child process with a watchdog so a hang cannot stall the test run.

Build and run the ANSI and Unicode test hosts with MSVC v141 and Windows SDK 10.0.20348.0. Pass the matching DLL path to RunProcessHandleTokenRuntime.ps1. The NSIS installer regression separately verifies the generated installer path on the installed Unicode NSIS host.

The x86 token spelling is preserved. This contribution does not claim x64 support or a security boundary.
