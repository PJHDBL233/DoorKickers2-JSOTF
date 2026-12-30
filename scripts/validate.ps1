[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$failures = [System.Collections.Generic.List[string]]::new()

function Add-Failure {
    param([Parameter(Mandatory)][string]$Message)
    $failures.Add($Message)
}

function Assert-Condition {
    param(
        [Parameter(Mandatory)][bool]$Condition,
        [Parameter(Mandatory)][string]$Message
    )

    if (-not $Condition) {
        Add-Failure $Message
    }
}

$requiredFiles = @(
    'CMakeLists.txt',
    'src/Plugin.cpp',
    'dk2ml/dk2ml.h',
    'dk2ml/dk2ml.hpp',
    'dk2ml/LICENSE',
    'mod.xml',
    'gui/jsotf.xml',
    'native/dk2_coalition.dll',
    'mod_image.jpg',
    'VERSION',
    'SHA256SUMS',
    'LICENSE',
    'NOTICE.md',
    'README.md',
    'README.zh-CN.md',
    'scripts/build.ps1'
)

foreach ($relativePath in $requiredFiles) {
    $fullPath = Join-Path $repoRoot $relativePath
    Assert-Condition (Test-Path -LiteralPath $fullPath -PathType Leaf) "Missing required file: $relativePath"
}

$version = (Get-Content -LiteralPath (Join-Path $repoRoot 'VERSION') -Raw).Trim()
Assert-Condition ($version -match '^\d+\.\d+\.\d+$') "VERSION is not a semantic version: '$version'"

$cmakeText = Get-Content -LiteralPath (Join-Path $repoRoot 'CMakeLists.txt') -Raw
$expectedCmakeVersion = 'project\(dk2_coalition VERSION ' + [regex]::Escape($version) + '\b'
Assert-Condition ($cmakeText -match $expectedCmakeVersion) "CMakeLists.txt project version does not match VERSION ($version)"

$pluginSource = Get-Content -LiteralPath (Join-Path $repoRoot 'src/Plugin.cpp') -Raw
$expectedManifest = 'DK2ML_PLUGIN_MANIFEST(DK2ML_API_VERSION, "JSOTF", "' + $version + '", "SuperMaxLightningBall", "", 116);'
Assert-Condition ($pluginSource.Contains($expectedManifest)) "src/Plugin.cpp manifest does not match VERSION ($version) or author metadata"
Assert-Condition ($pluginSource -match 'DK2ML_EXPORT\s+int\s+DK2ML_PluginInit\s*\(') 'src/Plugin.cpp is missing the DK2ML_PluginInit export'
Assert-Condition ($pluginSource -match 'game build 116 required') 'src/Plugin.cpp is missing the game build 116 guard'

$modDocument = $null
try {
    $modDocument = New-Object System.Xml.XmlDocument
    $modDocument.Load((Join-Path $repoRoot 'mod.xml'))
} catch {
    Add-Failure "mod.xml is not valid XML: $($_.Exception.Message)"
}

if ($null -ne $modDocument -and $null -ne $modDocument.DocumentElement) {
    Assert-Condition ($modDocument.DocumentElement.Name -eq 'Mod') 'mod.xml root element must be Mod'
    Assert-Condition ($modDocument.DocumentElement.GetAttribute('title') -eq 'JSOTF-Joint Operation') 'Unexpected mod title'
    Assert-Condition ($modDocument.DocumentElement.GetAttribute('gameVersion') -eq '116') 'Expected gameVersion 116'
    Assert-Condition ($modDocument.DocumentElement.GetAttribute('author') -eq 'SuperMaxLightningBall') 'Unexpected mod author'
    Assert-Condition ($modDocument.DocumentElement.GetAttribute('ugcId') -eq '3862783839') 'Unexpected Workshop ugcId'
    $description = $modDocument.DocumentElement.GetAttribute('description')
    Assert-Condition ($description -notmatch '\[Feature \d+\]') 'Template feature placeholder remains in mod description'
    Assert-Condition (([regex]::Matches($description, '\[b\]')).Count -eq ([regex]::Matches($description, '\[/b\]')).Count) 'Unbalanced BBCode bold tags in mod description'
}

$guiDocument = $null
try {
    $guiDocument = New-Object System.Xml.XmlDocument
    $guiDocument.Load((Join-Path $repoRoot 'gui/jsotf.xml'))
} catch {
    Add-Failure "gui/jsotf.xml is not valid XML: $($_.Exception.Message)"
}

if ($null -ne $guiDocument -and $null -ne $guiDocument.DocumentElement) {
    Assert-Condition ($guiDocument.DocumentElement.Name -eq 'GUIItems') 'gui/jsotf.xml root element must be GUIItems'

    $expectedNames = @(
        '#cf_plus',
        '#cf_roster',
        '#cf_roster_panel',
        '#cf_picker',
        '#cf_add_team',
        '#cf_pick_close'
    )
    foreach ($name in $expectedNames) {
        $namedNodes = $guiDocument.SelectNodes("//*[@name='$name']")
        Assert-Condition ($null -ne $namedNodes -and $namedNodes.Count -eq 1) "Expected exactly one GUI element named $name"
    }
}

$payloadFiles = @(
    'mod.xml',
    'gui/jsotf.xml',
    'native/dk2_coalition.dll',
    'mod_image.jpg'
)
$checksumFile = Join-Path $repoRoot 'SHA256SUMS'
if (Test-Path -LiteralPath $checksumFile -PathType Leaf) {
    $seen = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($line in (Get-Content -LiteralPath $checksumFile)) {
        if ([string]::IsNullOrWhiteSpace($line)) {
            continue
        }

        if ($line -notmatch '^([0-9a-fA-F]{64})  ([^/\\][^\\]*)$') {
            Add-Failure "Malformed SHA256SUMS line: $line"
            continue
        }

        $expectedHash = $Matches[1].ToLowerInvariant()
        $relativePath = $Matches[2].Replace('\', '/')
        $candidate = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $relativePath))
        $repoPrefix = $repoRoot.TrimEnd('\') + '\'

        if (-not $candidate.StartsWith($repoPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
            Add-Failure "Checksum path escapes repository: $relativePath"
            continue
        }

        if (-not (Test-Path -LiteralPath $candidate -PathType Leaf)) {
            Add-Failure "Checksummed file is missing: $relativePath"
            continue
        }

        $actualHash = (Get-FileHash -LiteralPath $candidate -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($actualHash -ne $expectedHash) {
            Add-Failure "SHA-256 mismatch for $relativePath"
        }

        [void]$seen.Add($relativePath)
    }

    foreach ($payloadFile in $payloadFiles) {
        Assert-Condition ($seen.Contains($payloadFile)) "SHA256SUMS does not cover $payloadFile"
    }
}

$placeholderPattern = '\[Feature [0-9]+\]|\[你的GitHub仓库链接\]|REPLACE_ME'
$textExtensions = @('.md', '.xml', '.ps1', '.yml', '.yaml', '.txt')
$textFiles = Get-ChildItem -LiteralPath $repoRoot -Recurse -File -Force | Where-Object {
    $relative = $_.FullName.Substring($repoRoot.Length).TrimStart('\').Replace('\', '/')
    $relative -notmatch '^(\.git|\.tools|build|dist)/' -and
    $relative -ne 'scripts/validate.ps1' -and
    $textExtensions -contains $_.Extension.ToLowerInvariant()
}

foreach ($file in $textFiles) {
    $hit = Select-String -LiteralPath $file.FullName -Pattern $placeholderPattern -CaseSensitive
    if ($null -ne $hit) {
        $relative = $file.FullName.Substring($repoRoot.Length).TrimStart('\').Replace('\', '/')
        Add-Failure "Template placeholder found in ${relative}:$($hit.LineNumber)"
    }
}

if ($failures.Count -gt 0) {
    Write-Host 'JSOTF validation failed:' -ForegroundColor Red
    foreach ($failure in $failures) {
        Write-Host " - $failure" -ForegroundColor Red
    }
    exit 1
}

Write-Host "JSOTF $version validation passed: metadata, XML, payload checksums, and required files are valid." -ForegroundColor Green
