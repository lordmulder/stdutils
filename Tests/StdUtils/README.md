# Process-termination cleanup regression

`ProcessTerminationCleanup.vcxproj` builds ANSI and Unicode child-process probes. `RunProcessTerminationCleanup.ps1` launches each probe with a watchdog timeout and verifies marker/exit results for process termination and explicit FreeLibrary.

Against the upstream baseline, invoke with `-ExpectedTerminationMarker Present` to confirm the test detects cleanup during process exit. Against the guarded candidate, use the default `Absent`. Explicit unload must write its marker in both cases.

Build with the local v141/SDK settings used by the StdUtils verification matrix. The test changes are standalone and do not depend on parser tests.
