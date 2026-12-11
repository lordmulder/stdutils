# StdUtils CRT ownership and reload regression

This fixture exercises a real Win32 StdUtils DLL through its NSIS plugin ABI. It checks the CRT argument table before and after explicit DLL unload, repeats load/call/unload cycles, and confirms that each DLL really unmaps.

ParameterParserRuntime.exe calls ParameterCnt 1,000 times per load for 25 cycles. It verifies that the MSVCRT argv table and strings remain valid and that the table stays stable across reloads. The host frees plugin output nodes with GlobalFree, matching the NSIS plugin allocator contract.

The host also patches StdUtils' MSVCRT free import. If a call tries to free a pointer inside the CRT argv allocation, the test records the attempt and suppresses that deallocation so the child process can report a deterministic failure instead of relying on OS heap-corruption policy. The historical pre-fix control at 68b355 attempted five such frees and exited 19 in the verified run. Current upstream b72cd8 passed with zero attempts in ANSI and Unicode. Tiny has no MSVCRT free import in the tested build, and its reload/stability assertions still run.

Build the host from the repository root:

powershell -NoProfile -ExecutionPolicy Bypass -File Tests/StdUtils/BuildParameterParserRuntime.ps1 -Configuration Release_Unicode

Use Release_ANSI for the ANSI host. Run against a full path to the matching StdUtils DLL:

powershell -NoProfile -ExecutionPolicy Bypass -File Tests/StdUtils/RunParameterParserRuntime.ps1 -RuntimeHost build/ParameterParserRuntime/Release_Unicode/ParameterParserRuntime.exe -StdUtilsDll path/to/StdUtils.dll -TimeoutSeconds 30

The runner isolates each DLL test in a child process and enforces a watchdog timeout. Run the Unicode host against Tiny; Tiny exposes the Unicode plugin ABI.

This is component-level DLL lifecycle coverage. It does not replace an NSIS installer test. The Windows CRT exports inspected here are legacy implementation details; the test records observed behavior for the tested MSVCRT rather than prescribing a portable CRT allocation strategy.
