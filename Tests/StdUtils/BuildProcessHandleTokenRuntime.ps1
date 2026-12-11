param(
    [ValidateSet('Release_ANSI','Release_Unicode')][string]$Configuration = 'Release_Unicode',
    [string]$WindowsSdkVersion = '10.0.20348.0',
    [string]$PlatformToolset = 'v141',
    [string]$OutputRoot = ''
)
$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$msbuild = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe'
if (!(Test-Path -LiteralPath $msbuild)) { throw "MSBuild not found: $msbuild" }
if ([string]::IsNullOrWhiteSpace($OutputRoot)) { $OutputRoot = Join-Path $env:LOCALAPPDATA 'StdUtils-ProcessHandleTokenRuntime' }
$output = Join-Path $OutputRoot $Configuration
$intermediate = Join-Path $output 'obj'
New-Item -ItemType Directory -Path $output -Force | Out-Null
& $msbuild (Join-Path $repoRoot 'Tests\StdUtils\ProcessHandleTokenRuntime.vcxproj') /nologo /m /t:Build "/p:Configuration=$Configuration" /p:Platform=Win32 "/p:PlatformToolset=$PlatformToolset" "/p:WindowsTargetPlatformVersion=$WindowsSdkVersion" "/p:OutDir=$output\" "/p:IntDir=$intermediate\"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Output (Join-Path $output 'ProcessHandleTokenRuntime.exe')
