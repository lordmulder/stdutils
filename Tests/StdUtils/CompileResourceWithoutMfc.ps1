param(
    [string]$WindowsSdkVersion = '10.0.20348.0',
    [string]$WindowsSdkRoot = ''
)

$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\Contrib\StdUtils')).Path
if ([string]::IsNullOrWhiteSpace($WindowsSdkRoot)) {
    $programFilesX86 = [Environment]::GetFolderPath('ProgramFilesX86')
    $WindowsSdkRoot = Join-Path $programFilesX86 'Windows Kits\10'
}
$rc = Join-Path $WindowsSdkRoot "bin\$WindowsSdkVersion\x86\rc.exe"
$sdkInclude = Join-Path $WindowsSdkRoot "Include\$WindowsSdkVersion"
foreach ($path in @($rc, (Join-Path $sdkInclude 'um'), (Join-Path $sdkInclude 'shared'))) {
    if (!(Test-Path -LiteralPath $path)) { throw "Required Windows SDK path not found: $path" }
}

$tempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("StdUtils-Resource-NoMfc-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tempRoot | Out-Null
try {
    Push-Location $projectRoot
    try {
        $output = Join-Path $tempRoot 'StdUtils.res'
        $arguments = @(
            '/nologo', '/D', 'NDEBUG', '/D', '_VC80_UPGRADE=0x0710',
            '/D', '_UNICODE', '/D', 'UNICODE', '/l', '0x0409',
            '/I', (Join-Path $sdkInclude 'um'),
            '/I', (Join-Path $sdkInclude 'shared'),
            '/I', (Join-Path $projectRoot 'src'),
            '/fo', $output, 'StdUtils.rc'
        )
        & $rc @arguments
        if ($LASTEXITCODE -ne 0) { throw "Resource compilation failed with exit code $LASTEXITCODE" }
        if (!(Test-Path -LiteralPath $output)) { throw 'Resource compiler returned success without producing StdUtils.res' }
        $hash = (Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash.ToLowerInvariant()
        Write-Output "Resource compilation passed without MFC. SHA256=$hash"
    } finally {
        Pop-Location
    }
} finally {
    Remove-Item -LiteralPath $tempRoot -Recurse -Force
}
