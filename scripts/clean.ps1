<#
.SYNOPSIS
    清理 LiteTools 的构建产物（build\ 与 LiteTools_x64\）。

.DESCRIPTION
    只删除仓库根下的 build\ 与 LiteTools_x64\ 两个目录；路径会先做越界校验。
    不会触碰源码（LiteTools\）、docs\、scripts\ 与依赖目录。
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($root) -or $root.Length -lt 4) {
    throw "拒绝清理：仓库根路径异常（$root）"
}
$rootFull = [System.IO.Path]::GetFullPath($root)

$targets = @('build', 'LiteTools_x64')
foreach ($name in $targets) {
    $path = Join-Path $rootFull $name
    if (-not (Test-Path -LiteralPath $path)) {
        Write-Host "跳过（不存在）：$path"
        continue
    }

    $resolved = (Resolve-Path -LiteralPath $path).Path
    if (-not $resolved.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "拒绝清理越界路径：$resolved"
    }

    Remove-Item -LiteralPath $resolved -Recurse -Force
    Write-Host "已删除：$resolved"
}

Write-Host '清理完成。' -ForegroundColor Green
