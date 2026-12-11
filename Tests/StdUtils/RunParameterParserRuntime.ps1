param(
    [Parameter(Mandatory=$true)][string]$RuntimeHost,
    [Parameter(Mandatory=$true)][string]$StdUtilsDll,
    [int]$TimeoutSeconds = 30,
    [string]$LogDirectory = ''
)
$ErrorActionPreference = 'Stop'
$RuntimeHost = (Resolve-Path -LiteralPath $RuntimeHost).Path
$StdUtilsDll = (Resolve-Path -LiteralPath $StdUtilsDll).Path
if ([string]::IsNullOrWhiteSpace($LogDirectory)) { $LogDirectory = Join-Path $env:TEMP 'StdUtils-Ownership-Logs' }
New-Item -ItemType Directory -Path $LogDirectory -Force | Out-Null
$stdoutPath = Join-Path $LogDirectory 'ParameterParserRuntime.stdout.log'
$stderrPath = Join-Path $LogDirectory 'ParameterParserRuntime.stderr.log'
$startInfo = New-Object System.Diagnostics.ProcessStartInfo
$startInfo.FileName = $RuntimeHost
$startInfo.Arguments = '"' + $StdUtilsDll + '" /probe=value --second=2'
$startInfo.UseShellExecute = $false
$startInfo.CreateNoWindow = $true
$startInfo.WindowStyle = [System.Diagnostics.ProcessWindowStyle]::Hidden
$startInfo.RedirectStandardOutput = $true
$startInfo.RedirectStandardError = $true
$process = New-Object System.Diagnostics.Process
$process.StartInfo = $startInfo
[void]$process.Start()
$stdoutTask = $process.StandardOutput.ReadToEndAsync()
$stderrTask = $process.StandardError.ReadToEndAsync()
if (!$process.WaitForExit($TimeoutSeconds * 1000)) {
    $process.Kill()
    $process.WaitForExit()
    Write-Error "Runtime ownership probe exceeded $TimeoutSeconds seconds and was terminated"
    exit 124
}
$process.WaitForExit()
$stdout = $stdoutTask.Result
$stderr = $stderrTask.Result
Set-Content -LiteralPath $stdoutPath -Value $stdout -Encoding UTF8
Set-Content -LiteralPath $stderrPath -Value $stderr -Encoding UTF8
$exitCode = $process.ExitCode
if ($stdout) { Write-Output $stdout.TrimEnd() }
if ($stderr) { [Console]::Error.WriteLine($stderr.TrimEnd()) }
Write-Output "ProcessExitCode=$exitCode"
if ($exitCode -ne 0) { Write-Error "Runtime ownership probe exited with code $exitCode"; exit 1 }
Write-Output 'Runtime ownership probe passed.'
exit 0

