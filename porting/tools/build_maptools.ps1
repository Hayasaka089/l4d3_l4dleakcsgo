[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$sourceRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$python = Join-Path $env:USERPROFILE '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
$msbuild = 'C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/MSBuild.exe'
Push-Location $sourceRoot
try {
    & $python 'porting/tools/configure_maptools.py'
    if ($LASTEXITCODE -ne 0) { throw 'Map tool configuration failed' }
    $projects = @('fgdlib/fgdlib','utils/libmad/libmad','utils/lzma/lzma','utils/vmpi/vmpi',
                  'materialsystem/shaderapiempty/shaderapiempty','utils/vbsp/vbsp',
                  'utils/vvis/vvis_dll','utils/vvis_launcher/vvis_launcher',
                  'utils/vrad/vrad_dll','utils/vrad_launcher/vrad_launcher')
    foreach ($project in $projects) {
        $label = ($project -split '/')[-1]
        & $msbuild ($project+'_win64__maptools_terror.vcxproj') /p:Configuration=Release /p:Platform=x64 /p:TerrorNoDeploy=true /m:4 /v:minimal *> ('porting/'+$label+'_maptools_console.log')
        if ($LASTEXITCODE -ne 0) { throw "Build failed: $label; inspect porting/$($label)_maptools_console.log" }
    }
    $dest = Join-Path $sourceRoot 'runtime/maptools/bin'
    New-Item -ItemType Directory -Force $dest | Out-Null
    Copy-Item '../game/bin/x64/*.dll' -Destination $dest
    foreach ($file in @('utils/vbsp/build_maptools/x64/Release/vbsp.exe',
        'utils/vvis/build_maptools/x64/Release/vvis_dll.dll',
        'utils/vrad/build_maptools/x64/Release/vrad_dll.dll',
        'utils/vvis_launcher/build_maptools/x64/Release/vvis.exe',
        'utils/vrad_launcher/build_maptools/x64/Release/vrad.exe',
        'materialsystem/shaderapiempty/build_maptools/x64/Release/shaderapiempty.dll')) {
        Copy-Item -LiteralPath $file -Destination $dest
    }
    $l4d2fgd = 'C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2/bin'
    Copy-Item "$l4d2fgd/*.fgd" -Destination $dest
} finally { Pop-Location }
