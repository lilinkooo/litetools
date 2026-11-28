<#
.SYNOPSIS
    Create a new LiteTools plugin from templates/plugin-template.

.DESCRIPTION
    Usage:
        .\scripts\new-plugin.ps1 -Name my-tool
        .\scripts\new-plugin.ps1 -Name my-tool -Id com.example.mytool -Title "My Tool"

    The script copies the template into LiteTools/plugins/<name>, replaces the
    placeholders, renames the files and registers the plugin in
    LiteTools/plugins/plugins.pro.

    Messages are ASCII on purpose: Windows PowerShell 5.1 may misread UTF-8
    scripts without a BOM, which would corrupt non-ASCII string literals.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Name,

    [string]$Id = '',

    [string]$Title = ''
)

$ErrorActionPreference = 'Stop'

if ($Name -notmatch '^[a-z][a-z0-9-]*$') {
    throw "Name must match ^[a-z][a-z0-9-]*$ (lowercase letters, digits, hyphen)."
}

$repo = Split-Path -Parent $PSScriptRoot
$templateDir = Join-Path $repo 'templates\plugin-template'
$pluginRoot = Join-Path $repo 'LiteTools\plugins'
$targetDir = Join-Path $pluginRoot $Name

if (-not (Test-Path -LiteralPath $templateDir)) {
    throw "Template not found: $templateDir"
}
if (Test-Path -LiteralPath $targetDir) {
    throw "Target already exists: $targetDir"
}
if (-not (Test-Path -LiteralPath $pluginRoot)) {
    throw "Plugin root not found: $pluginRoot"
}

if ([string]::IsNullOrWhiteSpace($Id)) {
    $Id = 'com.litetools.' + ($Name -replace '-', '')
}
if ([string]::IsNullOrWhiteSpace($Title)) {
    $Title = $Name
}

$classBase = ''
foreach ($part in ($Name -split '-')) {
    if ($part.Length -gt 0) {
        $classBase += $part.Substring(0, 1).ToUpperInvariant() + $part.Substring(1)
    }
}
$className = $classBase + 'Plugin'
$guard = ($Name.ToUpperInvariant() -replace '-', '_') + '_PLUGIN_H'
$pageId = $Name + '.home'

Copy-Item -LiteralPath $templateDir -Destination $targetDir -Recurse

$renameMap = @{
    'plugin.pro.in'        = "$Name.pro"
    'plugin_plugin.h.in'   = "${Name}_plugin.h"
    'plugin_plugin.cpp.in' = "${Name}_plugin.cpp"
    'plugin.qrc.in'        = "$Name.qrc"
    'README.md.in'         = 'README.md'
    'metadata.json.in'     = 'metadata.json'
}
foreach ($oldName in $renameMap.Keys) {
    $source = Join-Path $targetDir $oldName
    if (Test-Path -LiteralPath $source) {
        Move-Item -LiteralPath $source -Destination (Join-Path $targetDir $renameMap[$oldName])
    }
}

$replacements = [ordered]@{
    '__PLUGIN_NAME__'        = $Name
    '__PLUGIN_CLASS__'       = $className
    '__PLUGIN_GUARD__'       = $guard
    '__PLUGIN_ID__'          = $Id
    '__PLUGIN_TITLE__'       = $Title
    '__PAGE_ID__'            = $pageId
    '__PAGE_TITLE__'         = $Title
    '__PLUGIN_DESCRIPTION__' = 'Generated from the LiteTools plugin template'
}

$utf8 = New-Object System.Text.UTF8Encoding($false)
foreach ($file in Get-ChildItem -LiteralPath $targetDir -Recurse -File) {
    $text = [System.IO.File]::ReadAllText($file.FullName)
    foreach ($key in $replacements.Keys) {
        $text = $text.Replace($key, [string]$replacements[$key])
    }
    [System.IO.File]::WriteAllText($file.FullName, $text, $utf8)
}

$proPath = Join-Path $pluginRoot 'plugins.pro'
$lines = @(Get-Content -LiteralPath $proPath)
$registered = $false
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^\s*SUBDIRS\s*\+=') {
        if ($lines[$i] -match ('(^|\s)' + [regex]::Escape($Name) + '(\s|$)')) {
            $registered = $true
            break
        }
        $lines[$i] = $lines[$i].TrimEnd() + ' ' + $Name
        $registered = $true
        break
    }
}
if (-not $registered) {
    $lines += "SUBDIRS += $Name"
}
[System.IO.File]::WriteAllLines($proPath, [string[]]$lines, $utf8)

Write-Host "Plugin created: $targetDir"
Write-Host "  class : $className"
Write-Host "  id    : $Id"
Write-Host "  page  : $pageId"
Write-Host "Next: run qmake in Qt Creator, build, then enable the plugin in the app."
