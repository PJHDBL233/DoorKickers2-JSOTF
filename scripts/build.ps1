[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',

    [string]$BuildDirectory
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
if ([string]::IsNullOrWhiteSpace($BuildDirectory)) {
    $BuildDirectory = Join-Path $repoRoot 'build'
}
$buildPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($BuildDirectory)

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
    throw 'Visual Studio Installer (vswhere.exe) was not found. Install Visual Studio 2022 or its C++ Build Tools.'
}

$vsInstall = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($vsInstall)) {
    throw 'MSVC x64 build tools were not found. Install the Desktop development with C++ workload.'
}
$vsInstall = $vsInstall.Trim()

$vcvars = Join-Path $vsInstall 'VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath $vcvars -PathType Leaf)) {
    throw "Visual Studio x64 environment script was not found: $vcvars"
}

$originalPath = $env:PATH
try {
    $env:PATH = "$(Split-Path -Path $vswhere -Parent);$env:PATH"
    $command = "`"$vcvars`" >nul && cmake -S `"$repoRoot`" -B `"$buildPath`" -G Ninja -DCMAKE_BUILD_TYPE=$Configuration && cmake --build `"$buildPath`""
    & cmd.exe /d /s /c $command
    if ($LASTEXITCODE -ne 0) {
        throw "Native build failed with exit code $LASTEXITCODE."
    }
}
finally {
    $env:PATH = $originalPath
}

$dllPath = Join-Path $buildPath 'dk2_coalition.dll'
if (-not (Test-Path -LiteralPath $dllPath -PathType Leaf)) {
    throw "Build completed without producing $dllPath"
}

$version = (Get-Content -LiteralPath (Join-Path $repoRoot 'VERSION') -Raw).Trim()
$hash = (Get-FileHash -LiteralPath $dllPath -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host "Built JSOTF $version ($Configuration): $dllPath"
Write-Host "SHA-256: $hash"
