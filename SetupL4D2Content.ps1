[CmdletBinding()]
param(
    [string]$L4D2Path = $env:TERROR_L4D2_ROOT,
    [string]$GameRoot,
    [switch]$PreserveExisting
)
$ErrorActionPreference = 'Stop'
if (!$GameRoot) { $GameRoot = Join-Path $PSScriptRoot '../game' }

if (!$L4D2Path) {
    $steam = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
    if (!$steam) { $steam = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Steam' }
    $libraries = @($steam)
    $folders = Join-Path $steam 'steamapps/libraryfolders.vdf'
    if (Test-Path -LiteralPath $folders -PathType Leaf) {
        $libraries += Select-String -LiteralPath $folders -Pattern '^\s*"path"\s+"([^"]+)"' |
            ForEach-Object { $_.Matches[0].Groups[1].Value.Replace('\\', '\') }
    }
    $L4D2Path = $libraries | ForEach-Object { Join-Path $_ 'steamapps/common/Left 4 Dead 2' } |
        Where-Object { Test-Path -LiteralPath (Join-Path $_ 'left4dead2/pak01_dir.vpk') -PathType Leaf } |
        Select-Object -First 1
}
if (!$L4D2Path) {
    throw 'Instala Left 4 Dead 2 en Steam o define TERROR_L4D2_ROOT con la ruta de tu instalacion.'
}
$l4d2Root = (Resolve-Path -LiteralPath $L4D2Path).Path
if (!(Test-Path -LiteralPath (Join-Path $l4d2Root 'left4dead2/pak01_dir.vpk') -PathType Leaf)) {
    throw "No se encontro left4dead2/pak01_dir.vpk dentro de $l4d2Root"
}
$template = Join-Path $PSScriptRoot 'launcher_main/gameinfo.template.txt'
$text = [IO.File]::ReadAllText($template).Replace('@L4D2@', $l4d2Root.Replace('\','/'))
$encoding = [Text.UTF8Encoding]::new($false)

foreach ($root in @($GameRoot, (Join-Path $PSScriptRoot 'runtime'))) {
    $root = [IO.Path]::GetFullPath($root)
    $mod = Join-Path $root 'left4dead3'
    [void][IO.Directory]::CreateDirectory($mod)
    $configs = @{
        (Join-Path $mod 'gameinfo.txt') = $text
        (Join-Path $root 'steam_appid.txt') = '480' + [Environment]::NewLine
    }
    foreach ($file in $configs.Keys) {
        if (!$PreserveExisting -or !(Test-Path -LiteralPath $file -PathType Leaf)) {
            [IO.File]::WriteAllText($file, $configs[$file], $encoding)
        }
    }
}
$bootManifest = Join-Path $PSScriptRoot 'porting/l4d2_boot_materials_provenance.json'
$modRoots = @((Join-Path $GameRoot 'left4dead3'), (Join-Path $PSScriptRoot 'runtime/left4dead3'))
& (Join-Path $PSScriptRoot 'porting/tools/install_terror_boot_materials.ps1') -L4D2Root $l4d2Root -ModRoots $modRoots -ManifestPath $bootManifest
Write-Host "Contenido de Left 4 Dead 2 configurado desde $l4d2Root."
