[CmdletBinding()]
param(
    [string]$L4D2Path = $env:TERROR_L4D2_ROOT,
    [string]$GameRoot,
    [switch]$PreserveExisting
)
$ErrorActionPreference = 'Stop'
if (!$GameRoot) { $GameRoot = Join-Path $PSScriptRoot '../game' }

function Find-L4D2([string]$ExplicitRoot) {
    if ($ExplicitRoot) {
        if (Test-Path -LiteralPath (Join-Path $ExplicitRoot 'left4dead2/pak01_dir.vpk') -PathType Leaf) {
            return (Resolve-Path -LiteralPath $ExplicitRoot).Path
        }
        throw "Invalid L4D2 installation: $ExplicitRoot"
    }
    $steamRoots = @(
        (Get-ItemProperty 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
        (Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam' -ErrorAction SilentlyContinue).InstallPath
        (Get-ItemProperty 'HKLM:\SOFTWARE\Valve\Steam' -ErrorAction SilentlyContinue).InstallPath
        (Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Steam')
    ) | Where-Object { $_ } | Select-Object -Unique
    foreach ($steam in $steamRoots) {
        $libraries = @($steam)
        $vdf = Join-Path $steam 'steamapps/libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf -PathType Leaf) {
            $libraries += @(Select-String -LiteralPath $vdf -Pattern '^\s*"(?:path|\d+)"\s+"([^"\r\n]+)"' | ForEach-Object {
                $p = $_.Matches[0].Groups[1].Value.Replace('\\','\')
                if ([IO.Path]::IsPathRooted($p)) { $p }
            })
        }
        foreach ($lib in ($libraries | Select-Object -Unique)) {
            $apps = Join-Path $lib 'steamapps'
            $manifest = Join-Path $apps 'appmanifest_550.acf'
            $install = 'Left 4 Dead 2'
            if (Test-Path -LiteralPath $manifest -PathType Leaf) {
                $m = [regex]::Match([IO.File]::ReadAllText($manifest), '(?im)^\s*"installdir"\s+"([^"\r\n]+)"')
                if ($m.Success -and $m.Groups[1].Value -notmatch '[\\/:]|^\.{1,2}$') { $install = $m.Groups[1].Value }
            }
            $candidate = Join-Path (Join-Path $apps 'common') $install
            if (Test-Path -LiteralPath (Join-Path $candidate 'left4dead2/pak01_dir.vpk') -PathType Leaf) {
                return (Resolve-Path -LiteralPath $candidate).Path
            }
        }
    }
    throw 'Left 4 Dead 2 not found. Install Steam app 550 or rerun with -L4D2Path "D:\SteamLibrary\steamapps\common\Left 4 Dead 2".'
}

$L4D2Path = Find-L4D2 $L4D2Path
if (!$L4D2Path) {
    throw 'Instala Left 4 Dead 2 en Steam o define TERROR_L4D2_ROOT con la ruta de tu instalacion.'
}
$l4d2Root = (Resolve-Path -LiteralPath $L4D2Path).Path
if (!(Test-Path -LiteralPath (Join-Path $l4d2Root 'left4dead2/pak01_dir.vpk') -PathType Leaf)) {
    throw "No se encontro left4dead2/pak01_dir.vpk dentro de $l4d2Root"
}
$template = Join-Path $PSScriptRoot 'launcher_main/gameinfo.template.txt'
$text = [IO.File]::ReadAllText($template)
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
    if ($PreserveExisting) {
        $file = Join-Path $mod 'gameinfo.txt'
        $old = [IO.File]::ReadAllText($file)
        $new = [regex]::Replace($old, '(?i)(?:[A-Z]:[\\/][^"\r\n]*?[\\/]steamapps[\\/]common[\\/]Left 4 Dead 2[\\/]|\|l4d2_path\|/|@L4D2@/)', '|appid_550|')
        if ($new -cne $old) { [IO.File]::WriteAllText($file, $new, $encoding) }
    }
}
$bootManifest = Join-Path $PSScriptRoot 'porting/l4d2_boot_materials_provenance.json'
$modRoots = @((Join-Path $GameRoot 'left4dead3'), (Join-Path $PSScriptRoot 'runtime/left4dead3'))
& (Join-Path $PSScriptRoot 'porting/tools/install_terror_boot_materials.ps1') -L4D2Root $l4d2Root -ModRoots $modRoots -ManifestPath $bootManifest
Write-Host "Contenido de Left 4 Dead 2 configurado desde $l4d2Root."
