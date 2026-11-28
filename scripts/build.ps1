<#
.SYNOPSIS
    构建 LiteTools（Windows / MSVC）。

.DESCRIPTION
    工程位于 <repo>\LiteTools\LiteTools.pro，影子构建目录为 <repo>\build\windows-<config>\，
    产物输出到 <repo>\LiteTools_x64\。
    需要先进入 "x64 Native Tools Command Prompt"（或用 -QtDir 指定 Qt 根目录）。

.EXAMPLE
    .\scripts\build.ps1 -Config Release

.EXAMPLE
    .\scripts\build.ps1 -Config Debug -QtDir "D:\app\Qt\5.14.2\msvc2017_64"
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Release',

    # Qt 根目录（含 bin\qmake.exe）；留空则要求 PATH 中已有 qmake
    [string]$QtDir = ''
)

$ErrorActionPreference = 'Stop'

$root       = Split-Path -Parent $PSScriptRoot
$projectDir = Join-Path $root 'LiteTools'
$proFile    = Join-Path $projectDir 'LiteTools.pro'
$binDir     = Join-Path $root 'LiteTools_x64'
$buildDir   = Join-Path $root ('build\windows-' + $Config.ToLowerInvariant())
$qmakeConfig = $Config.ToLowerInvariant()

if (-not (Test-Path -LiteralPath $proFile)) {
    throw "未找到工程文件：$proFile"
}

# ---------------------------------------------------------------- qmake
if ($QtDir) {
    $qtBin = Join-Path $QtDir 'bin'
    $qmake = Join-Path $qtBin 'qmake.exe'
    if (-not (Test-Path -LiteralPath $qmake)) {
        throw "未找到 qmake：$qmake"
    }
    $env:PATH = $qtBin + ';' + $env:PATH
} else {
    $qmakeCmd = Get-Command qmake -ErrorAction SilentlyContinue
    if (-not $qmakeCmd) {
        throw 'PATH 中没有 qmake。请用 -QtDir 指定 Qt 根目录，或从 Qt 环境命令行运行。'
    }
    $qmake = $qmakeCmd.Source
}

Write-Host "工程    : $proFile"
Write-Host "qmake   : $qmake"
Write-Host "配置    : $Config"
Write-Host "构建目录: $buildDir"
Write-Host "产物目录: $binDir"

New-Item -ItemType Directory -Force -Path $binDir   | Out-Null
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

# ---------------------------------------------------------------- 构建
Push-Location $buildDir
try {
    & $qmake $proFile -spec win32-msvc ("CONFIG+=" + $qmakeConfig)
    if ($LASTEXITCODE -ne 0) {
        throw "qmake 失败（退出码 $LASTEXITCODE）"
    }

    $jom = Get-Command jom -ErrorAction SilentlyContinue
    if ($jom) {
        $maker = $jom.Source
    } else {
        $nmake = Get-Command nmake -ErrorAction SilentlyContinue
        if (-not $nmake) {
            throw '未找到 jom 或 nmake。请从 "x64 Native Tools Command Prompt" 运行本脚本。'
        }
        $maker = $nmake.Source
    }

    Write-Host "构建工具: $maker"
    & $maker
    if ($LASTEXITCODE -ne 0) {
        throw "构建失败（退出码 $LASTEXITCODE）"
    }
}
finally {
    Pop-Location
}

Write-Host ''
Write-Host "构建完成，产物目录：$binDir" -ForegroundColor Green
