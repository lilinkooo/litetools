<#
.SYNOPSIS
    Package LiteTools for Windows (windeployqt + zip, optional Inno Setup).

.DESCRIPTION
    Layout produced under dist/:

        dist/LiteTools-<version>-windows-x64/
            LiteTools.exe
            Qt5*.dll, platforms/, styles/, imageformats/, iconengines/, sqldrivers/
            plugins/            (hello.dll, clipboard.dll, ...)
            README.md
        dist/LiteTools-<version>-windows-x64.zip
        dist/LiteTools-<version>-setup.exe     (with -MakeInstaller)

    Prerequisites:
      - build output already exists in LiteTools_x64/ (use scripts/build.ps1)
      - windeployqt on PATH, or -QtDir pointing at the Qt root
      - Inno Setup 6 only when -MakeInstaller is used

    Messages are ASCII on purpose (Windows PowerShell 5.1 reads UTF-8 scripts
    without BOM as ANSI, which would corrupt non-ASCII literals).
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Release',

    [string]$QtDir = '',

    [switch]$MakeInstaller
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$projectDir = Join-Path $root 'LiteTools'
$binDir = Join-Path $root 'LiteTools_x64'
$exePath = Join-Path $binDir 'LiteTools.exe'
$versionFile = Join-Path $projectDir 'src\core\version.h'
$distDir = Join-Path $root 'dist'

if (-not (Test-Path -LiteralPath $exePath)) {
    throw "Executable not found: $exePath. Build first (scripts/build.ps1)."
}
if (-not (Test-Path -LiteralPath $versionFile)) {
    throw "Version file not found: $versionFile"
}

$versionMatch = Select-String -Path $versionFile -Pattern '#define\s+LT_VERSION_STRING\s+"([^"]+)"' |
    Select-Object -First 1
if (-not $versionMatch) {
    throw "Cannot parse LT_VERSION_STRING from $versionFile"
}
$version = $versionMatch.Matches[0].Groups[1].Value

$packageName = "LiteTools-$version-windows-x64"
$stage = Join-Path $distDir $packageName

if (Test-Path -LiteralPath $stage) {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stage | Out-Null

# ---------------------------------------------------------------- exe + Qt
Copy-Item -LiteralPath $exePath -Destination $stage

$windeployqt = $null
if ($QtDir) {
    $candidate = Join-Path $QtDir 'bin\windeployqt.exe'
    if (Test-Path -LiteralPath $candidate) {
        $windeployqt = $candidate
    }
} else {
    $command = Get-Command windeployqt -ErrorAction SilentlyContinue
    if ($command) {
        $windeployqt = $command.Source
    }
}
if (-not $windeployqt) {
    throw "windeployqt not found. Pass -QtDir or add Qt bin to PATH."
}

$qtRoot = if ($QtDir) { $QtDir } else { Split-Path -Parent (Split-Path -Parent $windeployqt) }

Write-Host "Version     : $version"
Write-Host "windeployqt : $windeployqt"
Write-Host "Qt root     : $qtRoot"
Write-Host "Stage       : $stage"

$deployArgs = @(
    '--no-translations',
    '--no-system-d3d-compiler',
    '--no-opengl-sw',
    '--compiler-runtime',
    '--dir', $stage,
    $exePath
)
if ($Config -eq 'Release') {
    $deployArgs = @('--release') + $deployArgs
} else {
    $deployArgs = @('--debug') + $deployArgs
}

& $windeployqt @deployArgs
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

function Ensure-QtPlugin([string]$subDir, [string]$fileName) {
    $destination = Join-Path $stage "$subDir\$fileName"
    if (Test-Path -LiteralPath $destination) {
        return
    }
    $source = Join-Path $qtRoot "plugins\$subDir\$fileName"
    if (Test-Path -LiteralPath $source) {
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
        Copy-Item -LiteralPath $source -Destination $destination
        Write-Host "  + $subDir/$fileName"
    } else {
        Write-Warning "Missing Qt plugin: $source"
    }
}

# windeployqt may not detect these because they are loaded at runtime only
Ensure-QtPlugin 'sqldrivers'  'qsqlite.dll'
Ensure-QtPlugin 'imageformats' 'qsvg.dll'
Ensure-QtPlugin 'iconengines' 'qsvgicon.dll'

# ---------------------------------------------------------------- our plugins
$pluginSource = Join-Path $binDir 'plugins'
if (Test-Path -LiteralPath $pluginSource) {
    Copy-Item -LiteralPath $pluginSource -Destination (Join-Path $stage 'plugins') -Recurse -Force
    $deployedPlugins = @(Get-ChildItem -Path (Join-Path $stage 'plugins') -Filter '*.dll' -File)
    if ($deployedPlugins.Count -eq 0) {
        Write-Warning "No plugin dll found in $pluginSource"
    } else {
        Write-Host "Plugins     : $($deployedPlugins.Count) dll"
    }
} else {
    Write-Warning "Plugin directory not found: $pluginSource"
}

foreach ($document in @('README.md', 'LICENSE', 'LICENSE.txt')) {
    $source = Join-Path $root $document
    if (Test-Path -LiteralPath $source) {
        Copy-Item -LiteralPath $source -Destination $stage
    }
}

# ---------------------------------------------------------------- zip
$zipPath = Join-Path $distDir "$packageName.zip"
if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Compress-Archive -Path $stage -DestinationPath $zipPath
Write-Host "Zip         : $zipPath"

# ---------------------------------------------------------------- installer
if ($MakeInstaller) {
    $iscc = (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source
    if (-not $iscc) {
        foreach ($candidate in @(
            'C:\Program Files (x86)\Inno Setup 6\ISCC.exe',
            'C:\Program Files\Inno Setup 6\ISCC.exe')) {
            if (Test-Path -LiteralPath $candidate) {
                $iscc = $candidate
                break
            }
        }
    }
    if (-not $iscc) {
        throw "Inno Setup 6 (ISCC.exe) not found. Install it or drop -MakeInstaller."
    }

    $templatePath = Join-Path $root 'packaging\windows\installer.iss.in'
    if (-not (Test-Path -LiteralPath $templatePath)) {
        throw "Installer template not found: $templatePath"
    }

    $iss = Get-Content -Raw -LiteralPath $templatePath
    $iss = $iss.Replace('@APP_NAME@', 'LiteTools')
    $iss = $iss.Replace('@VERSION@', $version)
    $iss = $iss.Replace('@STAGE_DIR@', $stage)
    $iss = $iss.Replace('@OUTPUT_DIR@', $distDir)

    $issPath = Join-Path $distDir 'LiteTools.iss'
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($issPath, $iss, $utf8)

    Write-Host "ISCC        : $iscc"
    & $iscc $issPath
    if ($LASTEXITCODE -ne 0) {
        throw "ISCC failed with exit code $LASTEXITCODE"
    }
    Write-Host "Installer   : $(Join-Path $distDir "LiteTools-$version-setup.exe")"
}

Write-Host ''
Write-Host "Package ready: $stage" -ForegroundColor Green
