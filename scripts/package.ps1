[CmdletBinding()]
param(
    [string]$OutputDirectory
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
& pwsh -NoProfile -File (Join-Path $PSScriptRoot 'validate.ps1')
if ($LASTEXITCODE -ne 0) {
    throw 'Validation failed; no package was created.'
}

$version = (Get-Content -LiteralPath (Join-Path $repoRoot 'VERSION') -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') {
    throw "VERSION must be a semantic version, got '$version'."
}

if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path $repoRoot 'dist'
}
$distDirectory = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
[void](New-Item -ItemType Directory -Path $distDirectory -Force)

$stageRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("JSOTF-package-" + [System.Guid]::NewGuid().ToString('N'))
$stageMod = Join-Path $stageRoot 'JSOTF'
[void](New-Item -ItemType Directory -Path $stageMod -Force)

try {
    $payload = @(
        'mod.xml',
        'mod_image.jpg',
        'README.md',
        'README.zh-CN.md',
        'LICENSE',
        'NOTICE.md',
        'gui',
        'native'
    )

    foreach ($item in $payload) {
        Copy-Item -LiteralPath (Join-Path $repoRoot $item) -Destination $stageMod -Recurse -Force
    }

    $archivePath = Join-Path $distDirectory "JSOTF-$version.zip"
    if (Test-Path -LiteralPath $archivePath) {
        Remove-Item -LiteralPath $archivePath -Force
    }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [System.IO.Compression.ZipFile]::CreateFromDirectory(
        $stageMod,
        $archivePath,
        [System.IO.Compression.CompressionLevel]::Optimal,
        $true
    )

    $archiveHash = (Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash.ToLowerInvariant()
    $archiveName = Split-Path -Path $archivePath -Leaf
    $checksumPath = "$archivePath.sha256"
    [System.IO.File]::WriteAllText(
        $checksumPath,
        "$archiveHash  $archiveName`n",
        [System.Text.UTF8Encoding]::new($false)
    )

    Write-Host "Created $archivePath"
    Write-Host "SHA-256: $archiveHash"
}
finally {
    if (Test-Path -LiteralPath $stageRoot) {
        Remove-Item -LiteralPath $stageRoot -Recurse -Force
    }
}
