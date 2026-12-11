# StdUtils DLL lifecycle regression

This test-only fixture characterizes current unload cleanup without changing DllMain. It covers explicit FreeLibrary, ExitProcess, successful callback registration, registration failure, NSPIM_UNLOAD notification order, TimerUtils creation/destruction, and three repeated explicit load/unload cycles.

The host patches the plugin's MessageBox import to record an unexpected active-timer warning and the UnregisterClass import to record cleanup without showing UI. Every run is isolated in a child process with a watchdog timeout.

Successful explicit-unload cycles record: registration, timer created, timer destroyed, NSPIM_UNLOAD enter/return, UnregisterClass cleanup, and module unmapped. Registration-failure mode records failed registration attempts for both TimerCreate and TimerDestroy, then confirms cleanup still runs. ExitProcess mode records timer cleanup during detach. These tests preserve the maintainer's expectation that detach cleanup occurs; they do not change or prescribe a DllMain detach policy.

Build ANSI and Unicode hosts with MSVC v141/Win32, then run each against the matching current StdUtils.dll using RunDllLifecycleRuntime.ps1. Tiny is not applicable because it does not export TimerCreate.

The tests detect hangs and ordering regressions under single-threaded host calls. They do not establish safety for unloading a DLL concurrently with plugin code still executing.
