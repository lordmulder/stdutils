param(
    [Parameter(Mandatory=$true)][string]$RuntimeHost,
    [Parameter(Mandatory=$true)][string]$StdUtilsDll,
    [int]$TimeoutSeconds = 20,
    [string]$LogDirectory = ''
)
$ErrorActionPreference = 'Stop'
$RuntimeHost = (Resolve-Path -LiteralPath $RuntimeHost).Path
$StdUtilsDll = (Resolve-Path -LiteralPath $StdUtilsDll).Path
if ([string]::IsNullOrWhiteSpace($LogDirectory)) { $LogDirectory = Join-Path $env:TEMP 'StdUtils-ProcessHandleToken-Logs' }
New-Item -ItemType Directory -Path $LogDirectory -Force | Out-Null
$startInfo = New-Object System.Diagnostics.ProcessStartInfo
$startInfo.FileName = $RuntimeHost
$startInfo.Arguments = '"' + $StdUtilsDll + '"'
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
    Write-Error "Process handle token test exceeded $TimeoutSeconds seconds"
    exit 124
}
$process.WaitForExit()
$stdout = $stdoutTask.Result
$stderr = $stderrTask.Result
$enc = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText((Join-Path $LogDirectory 'stdout.log'), $stdout, $enc)
[IO.File]::WriteAllText((Join-Path $LogDirectory 'stderr.log'), $stderr, $enc)
if ($stdout) { Write-Output $stdout.TrimEnd() }
if ($stderr) { [Console]::Error.WriteLine($stderr.TrimEnd()) }
$exitCode = $process.ExitCode
Write-Output "ProcessExitCode=$exitCode"
exit $exitCode
