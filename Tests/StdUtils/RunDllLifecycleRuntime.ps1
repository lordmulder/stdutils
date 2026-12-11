param(
    [Parameter(Mandatory=$true)][string]$RuntimeHost,
    [Parameter(Mandatory=$true)][string]$StdUtilsDll,
    [ValidateSet('explicit','registration-failure','exit')][string]$Mode,
    [int]$TimeoutSeconds = 20,
    [string]$LogDirectory = ''
)
$ErrorActionPreference = 'Stop'
$RuntimeHost = (Resolve-Path -LiteralPath $RuntimeHost).Path
$StdUtilsDll = (Resolve-Path -LiteralPath $StdUtilsDll).Path
if ([string]::IsNullOrWhiteSpace($LogDirectory)) { $LogDirectory = Join-Path $env:TEMP 'StdUtils-DllLifecycleRuntime' }
New-Item -ItemType Directory -Path $LogDirectory -Force | Out-Null
$events = Join-Path $LogDirectory 'events.log'
$stdoutPath = Join-Path $LogDirectory 'stdout.log'
$stderrPath = Join-Path $LogDirectory 'stderr.log'
Remove-Item -LiteralPath $events -Force -ErrorAction SilentlyContinue
$info = New-Object System.Diagnostics.ProcessStartInfo
$info.FileName = $RuntimeHost
$info.Arguments = '"' + $StdUtilsDll + '" "' + $events + '" ' + $Mode
$info.UseShellExecute = $false
$info.CreateNoWindow = $true
$info.WindowStyle = [System.Diagnostics.ProcessWindowStyle]::Hidden
$info.RedirectStandardOutput = $true
$info.RedirectStandardError = $true
$process = New-Object System.Diagnostics.Process
$process.StartInfo = $info
[void]$process.Start()
$outTask = $process.StandardOutput.ReadToEndAsync()
$errTask = $process.StandardError.ReadToEndAsync()
if (!$process.WaitForExit($TimeoutSeconds * 1000)) { $process.Kill(); $process.WaitForExit(); Write-Error 'Lifecycle child exceeded watchdog timeout'; exit 124 }
$process.WaitForExit()
$stdout = $outTask.Result
$stderr = $errTask.Result
$enc = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText($stdoutPath, $stdout, $enc)
[IO.File]::WriteAllText($stderrPath, $stderr, $enc)
$actual = @(); if (Test-Path -LiteralPath $events) { $actual = @(Get-Content -LiteralPath $events) }
$expected = @()
switch ($Mode) {
    'explicit' { for($i=0; $i -lt 3; ++$i) { $expected += @('register','timer-created','timer-destroyed','unload-callback-enter','unload-callback-return','cleanup-unregister-class','unmapped') } }
    'registration-failure' { $expected = @('register-failed','timer-created','register-failed','timer-destroyed','cleanup-unregister-class','unmapped') }
    'exit' { $expected = @('register','timer-created','timer-destroyed','exit-process','cleanup-unregister-class') }
}
$exitCode = $process.ExitCode
if ($stdout) { Write-Output $stdout.TrimEnd() }
if ($stderr) { [Console]::Error.WriteLine($stderr.TrimEnd()) }
Write-Output "ProcessExitCode=$exitCode EventCount=$($actual.Count)"
if (($exitCode -ne 0) -or ($actual.Count -ne $expected.Count)) { Write-Error 'Lifecycle child exit/event count differs from expectation'; exit 1 }
for($i=0; $i -lt $expected.Count; ++$i) { if($actual[$i] -ne $expected[$i]) { Write-Error "Event $i was '$($actual[$i])', expected '$($expected[$i])'"; exit 1 } }
Write-Output 'DLL lifecycle probe passed.'
exit 0
