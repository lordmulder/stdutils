param(
    [Parameter(Mandatory = $true)][string]$PluginPath,
    [ValidateSet('Present', 'Absent')][string]$ExpectedTerminationMarker = 'Absent',
    [int]$TimeoutMilliseconds = 15000
)

$probe = Join-Path $PSScriptRoot 'ProcessTerminationCleanup.exe'
if(-not (Test-Path -LiteralPath $PluginPath)) { throw "Plugin DLL not found: $PluginPath" }
if(-not (Test-Path -LiteralPath $probe)) { throw "Probe executable not found: $probe" }

function Invoke-Probe([string]$Mode) {
    $marker = Join-Path $env:TEMP ("StdUtils-cleanup-" + [guid]::NewGuid().ToString('N') + '.marker')
    $start = [System.Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $probe
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    [void]$start.ArgumentList.Add($PluginPath)
    [void]$start.ArgumentList.Add($marker)
    if($Mode -eq 'freelibrary') { [void]$start.ArgumentList.Add('freelibrary') }

    $process = [System.Diagnostics.Process]::Start($start)
    $stdoutTask = $process.StandardOutput.ReadToEndAsync()
    $stderrTask = $process.StandardError.ReadToEndAsync()
    if(-not $process.WaitForExit($TimeoutMilliseconds)) {
        $process.Kill($true)
        $process.WaitForExit()
        throw "Probe timed out in mode '$Mode' after $TimeoutMilliseconds ms"
    }
    $stdout = $stdoutTask.GetAwaiter().GetResult()
    $stderr = $stderrTask.GetAwaiter().GetResult()
    $hasMarker = Test-Path -LiteralPath $marker
    $result = [pscustomobject]@{ Mode=$Mode; ExitCode=$process.ExitCode; Marker=$hasMarker; Stdout=$stdout.Trim(); Stderr=$stderr.Trim() }
    $process.Dispose()
    if($hasMarker) { Remove-Item -LiteralPath $marker -Force }
    return $result
}

$termination = Invoke-Probe 'process'
$explicit = Invoke-Probe 'freelibrary'
Write-Output "Mode=$($termination.Mode) exit=$($termination.ExitCode) marker=$($termination.Marker) stderr=$($termination.Stderr)"
Write-Output "Mode=$($explicit.Mode) exit=$($explicit.ExitCode) marker=$($explicit.Marker) stderr=$($explicit.Stderr)"
if($termination.ExitCode -ne 0) { throw "Process-exit probe returned $($termination.ExitCode)" }
$expected = ($ExpectedTerminationMarker -eq 'Present')
if($termination.Marker -ne $expected) { throw "Process marker was $($termination.Marker); expected $expected" }
if($explicit.ExitCode -ne 0 -or -not $explicit.Marker) { throw 'Explicit FreeLibrary did not complete cleanup as expected' }
Write-Output 'PASS: process termination expectation and explicit-unload cleanup verified.'
