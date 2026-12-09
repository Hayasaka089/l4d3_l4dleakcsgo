[CmdletBinding()]
param([ValidateSet('x64','x86','both')][string]$Architecture='both')
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../../..").Path
$vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools not found' }
$vcvars=Join-Path $vs 'VC/Auxiliary/Build/vcvarsall.bat'
$arches=if ($Architecture -eq 'both') { @('x64','x86') } else { @($Architecture) }
foreach ($arch in $arches) {
    $out=Join-Path $PSScriptRoot "build_terror/$arch/Release"
    New-Item -ItemType Directory -Force $out | Out-Null
    $sources=@(Get-ChildItem "$PSScriptRoot/source/libspeex" -Filter '*.c' | Where-Object Name -notlike 'testenc*' | ForEach-Object FullName)
    $cpp=@("$PSScriptRoot/VoiceEncoder_Speex.cpp","$PSScriptRoot/../frame_encoder/voice_codec_frame.cpp")
    $inputs=@($sources)+$cpp+@(Get-ChildItem "$PSScriptRoot/source/libspeex" -Filter '*.h' | ForEach-Object FullName)+@("$PSScriptRoot/VoiceEncoder_Speex.h","$PSScriptRoot/../frame_encoder/iframeencoder.h","$root/engine/audio/public/ivoicecodec.h","$root/public/tier1/interface.h","$root/public/tier0/platform.h",$PSCommandPath)
    $dll=Join-Path $out 'vaudio_speex.dll'
    $stamp=Join-Path $out 'inputs.sha256'
    $fingerprint=(($inputs | ForEach-Object {(Get-FileHash -LiteralPath $_).Hash}) -join '')
    if (!(Test-Path $dll) -or !(Test-Path $stamp) -or (Get-Content $stamp -Raw).Trim() -ne $fingerprint) {
        $archFlags=if ($arch -eq 'x64') {'/D PLATFORM_64BITS /D COMPILER_MSVC64 /D WIN64'} else {'/D COMPILER_MSVC32'}
        $cfiles=($sources | ForEach-Object {'"'+$_+'"'}) -join ' '
        $cppfiles=($cpp | ForEach-Object {'"'+$_+'"'}) -join ' '
        $objects=(@($sources)+$cpp | ForEach-Object {'"'+[IO.Path]::GetFileNameWithoutExtension($_)+'.obj"'}) -join ' '
        $common='/nologo /c /O2 /MT /DNDEBUG /DRELEASE /D_CRT_SECURE_NO_WARNINGS /DWIN32 /D_WINDOWS /D TERROR /D TERROR_STANDALONE_SPEEX /D COMPILER_MSVC'
        $incs="/I`"$root/public`" /I`"$root/public/tier1`" /I`"$root/public/tier0`" /I`"$root/engine`" /I`"$root/engine/audio/public`" /I`"$PSScriptRoot/../frame_encoder`" /I`"$PSScriptRoot/source/libspeex`""
        $cmd=Join-Path $out 'compile.cmd'
        @(
            '@echo off',
            "call `"$vcvars`" $arch >nul",
            'if errorlevel 1 exit /b 1',
            "cl $common /TC $cfiles",
            'if errorlevel 1 exit /b 1',
            "cl $common $archFlags $incs /EHsc /std:c++17 /TP $cppfiles",
            'if errorlevel 1 exit /b 1',
            "link /nologo /DLL /OUT:vaudio_speex.dll $objects",
            'exit /b %errorlevel%'
        ) | Set-Content -Encoding ASCII $cmd
        Push-Location $out
        try { & cmd.exe /d /c compile.cmd; if ($LASTEXITCODE) { throw "Speex $arch build failed" } }
        finally { Pop-Location }
        $fingerprint | Set-Content -Encoding ASCII $stamp
    }
    $bin=if ($arch -eq 'x64') {'bin/x64'} else {'bin'}
    foreach ($dest in @("$root/runtime/$bin","$root/../game/$bin")) {
        New-Item -ItemType Directory -Force $dest | Out-Null
        $target=Join-Path $dest 'vaudio_speex.dll'
        if (!(Test-Path $target) -or (Get-FileHash $target).Hash -ne (Get-FileHash $dll).Hash) {
            if (Test-Path $target) {
                $backup=Join-Path $out ('vaudio_speex.before-'+(Get-Date -Format yyyyMMdd_HHmmssfff)+'.dll')
                Copy-Item -LiteralPath $target -Destination $backup
            }
            Copy-Item -LiteralPath $dll -Destination $target -Force
        }
        Copy-Item -LiteralPath "$PSScriptRoot/source/COPYING" -Destination (Join-Path $dest 'Speex-COPYING.txt') -Force
        Get-FileHash -LiteralPath $target
    }
}
