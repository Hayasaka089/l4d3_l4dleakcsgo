[CmdletBinding()]
param(
    [ValidateSet('Win32', 'x64')][string]$Platform = 'x64',
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release',
    [string]$SourceRoot,
    [string]$VisualStudioInstall,
    [string]$L4D2Root = $env:TERROR_L4D2_ROOT
)

$ErrorActionPreference = 'Stop'
if (!$SourceRoot) {
    $SourceRoot = Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '../..'
}
$SourceRoot = (Resolve-Path -LiteralPath $SourceRoot).Path
$cache = Join-Path $env:LOCALAPPDATA 'L4D3/BuildDependencies'
[void][IO.Directory]::CreateDirectory($cache)
Import-Module (Join-Path $PSHOME 'Modules/Microsoft.PowerShell.Utility/Microsoft.PowerShell.Utility.psd1')
Add-Type -AssemblyName System.IO.Compression.FileSystem

function Get-BuildPackage($Uri, $Sha256) {
    $file = Join-Path $cache ($Sha256.ToLowerInvariant() + '-' + [IO.Path]::GetFileName(([uri]$Uri).AbsolutePath))
    if ((Test-Path -LiteralPath $file -PathType Leaf) -and (Get-FileHash -LiteralPath $file).Hash -eq $Sha256) {
        return $file
    }

    $download = "$file.$([guid]::NewGuid().ToString('N')).tmp"
    try {
        Write-Host "Descargando $Uri"
        & curl.exe --fail --location --silent --show-error --retry 2 --connect-timeout 15 --max-time 180 --output $download $Uri
        if ($LASTEXITCODE -ne 0) { throw "No se pudo descargar $Uri (curl $LASTEXITCODE)" }
        if ((Get-FileHash -LiteralPath $download).Hash -ne $Sha256) {
            throw "SHA-256 inesperado para $Uri"
        }
        Move-Item -LiteralPath $download -Destination $file -Force
        return $file
    } finally {
        if (Test-Path -LiteralPath $download -PathType Leaf) {
            Remove-Item -LiteralPath $download
        }
    }
}

function Install-BuildFile($Source, $RelativePath, $ZipEntry) {
    $destination = Join-Path $SourceRoot $RelativePath
    if (Test-Path -LiteralPath $destination -PathType Leaf) { return }

    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $destination))
    $temporary = "$destination.$([guid]::NewGuid().ToString('N')).tmp"
    try {
        if ($ZipEntry) {
            [IO.Compression.ZipFileExtensions]::ExtractToFile($ZipEntry, $temporary)
        } else {
            Copy-Item -LiteralPath $Source -Destination $temporary
        }
        try {
            [IO.File]::Move($temporary, $destination)
        } catch {
            if (!(Test-Path -LiteralPath $destination -PathType Leaf)) { throw }
        }
    } finally {
        if (Test-Path -LiteralPath $temporary -PathType Leaf) {
            Remove-Item -LiteralPath $temporary
        }
    }
}

function Install-ZipEntry($Archive, $Entry, $RelativePath) {
    $zip = [IO.Compression.ZipFile]::OpenRead($Archive)
    try {
        $item = $zip.GetEntry($Entry)
        if (!$item) { throw "El archivo $Entry falta en $Archive" }
        Install-BuildFile -RelativePath $RelativePath -ZipEntry $item
    } finally {
        $zip.Dispose()
    }
}

function Install-SteamWin32ImportLibrary {
    $destination = Join-Path $SourceRoot 'runtime/lib/steam_api.lib'

    if (!$L4D2Root) {
        $steam = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
        if (!$steam) { $steam = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Steam' }
        $libraries = @($steam)
        $vdf = Join-Path $steam 'steamapps/libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf -PathType Leaf) {
            $libraries += Select-String -LiteralPath $vdf -Pattern '^\s*"path"\s+"([^"]+)"' |
                ForEach-Object { $_.Matches[0].Groups[1].Value.Replace('\\', '\') }
        }
        $L4D2Root = $libraries | ForEach-Object { Join-Path $_ 'steamapps/common/Left 4 Dead 2' } |
            Where-Object { Test-Path -LiteralPath (Join-Path $_ 'bin/steam_api.dll') -PathType Leaf } |
            Select-Object -First 1
    }
    if (!$L4D2Root) { throw 'Win32 necesita la instalacion de Left 4 Dead 2. Si esta en otra ruta, define TERROR_L4D2_ROOT.' }
    $dll = Join-Path $L4D2Root 'bin/steam_api.dll'
    Install-BuildFile $dll "$runtimeDependencies/steam_api.dll"
    if (Test-Path -LiteralPath $destination -PathType Leaf) { return }
    if (!$VisualStudioInstall) { throw 'Ejecuta BuildTerror.bat para detectar las herramientas MSVC de Visual Studio.' }
    $toolsVersion = (Get-Content -Raw -LiteralPath (Join-Path $VisualStudioInstall 'VC/Auxiliary/Build/Microsoft.VCToolsVersion.default.txt')).Trim()
    $tools = Join-Path $VisualStudioInstall "VC/Tools/MSVC/$toolsVersion/bin/Hostx64/x86"
    $listing = & (Join-Path $tools 'dumpbin.exe') /nologo /exports $dll
    if ($LASTEXITCODE -ne 0) { throw "No se pudieron consultar las exportaciones de $dll" }
    $exports = @($listing | ForEach-Object {
        if ($_ -match '^\s*\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:=|$)') { $Matches[1] }
    })
    if ('SteamAPI_Init' -notin $exports -or 'SteamInternal_FindOrCreateUserInterface' -notin $exports) {
        throw "La DLL de Steam instalada no ofrece la interfaz esperada: $dll"
    }
    $definition = Join-Path $cache ("steam_api-" + [guid]::NewGuid().ToString('N') + '.def')
    $temporaryLib = [IO.Path]::ChangeExtension($definition, '.lib')
    try {
        Set-Content -LiteralPath $definition -Encoding Ascii -Value (@('LIBRARY steam_api.dll', 'EXPORTS') + $exports)
        & (Join-Path $tools 'lib.exe') /nologo /machine:x86 "/def:$definition" "/out:$temporaryLib"
        if ($LASTEXITCODE -ne 0) { throw 'No se pudo generar steam_api.lib para Win32.' }
        Install-BuildFile $temporaryLib 'runtime/lib/steam_api.lib'
    } finally {
        foreach ($file in @($definition, $temporaryLib, [IO.Path]::ChangeExtension($definition, '.exp'))) {
            if (Test-Path -LiteralPath $file -PathType Leaf) { Remove-Item -LiteralPath $file }
        }
    }
}

if (!(Test-Path -LiteralPath (Join-Path $SourceRoot 'devtools/bin/protoc.exe') -PathType Leaf)) {
    $package = Get-BuildPackage 'https://github.com/protocolbuffers/protobuf/releases/download/v2.5.0/protoc-2.5.0-win32.zip' '5f4a4038ad40d204c83b0e485efa862c144c27b4c4dacfe7f25b0de09692fba1'
    Install-ZipEntry $package 'protoc.exe' 'devtools/bin/protoc.exe'
}
Install-BuildFile (Join-Path $SourceRoot 'porting/runtime_campaign_probe_20261129/left4dead3/steam.inf') 'runtime/left4dead3/steam.inf'

$directxArch = if ($Platform -eq 'x64') { 'x64' } else { 'x86' }
$directxLib = "runtime/lib/$Platform/sdk/d3dx9.lib"
$runtimeDependencies = "runtime/dependencies/$Platform"
$directxDlls = @('D3DX9_43.dll', 'D3DCompiler_43.dll')
$directxFiles = @($directxLib) + ($directxDlls | ForEach-Object { "$runtimeDependencies/$_" })
if ($directxFiles | Where-Object { !(Test-Path -LiteralPath (Join-Path $SourceRoot $_) -PathType Leaf) }) {
    $package = Get-BuildPackage 'https://api.nuget.org/v3-flatcontainer/microsoft.dxsdk.d3dx/9.29.952.8/microsoft.dxsdk.d3dx.9.29.952.8.nupkg' 'ead0906ae8a26c18a7525da7490127a2110f7c58f18293738283e30e97c6ea4b'
    Install-ZipEntry $package "build/native/release/lib/$directxArch/d3dx9.lib" $directxLib
    foreach ($dll in $directxDlls) {
        Install-ZipEntry $package "build/native/release/bin/$directxArch/$dll" "$runtimeDependencies/$dll"
    }
}

$nvapi = Get-Content -Raw -LiteralPath (Join-Path $SourceRoot 'porting/nvapi_sdk_provenance.json') | ConvertFrom-Json
foreach ($entry in $nvapi | Where-Object { $_.path -like "runtime/lib/$Platform/*" }) {
    if (!(Test-Path -LiteralPath (Join-Path $SourceRoot $entry.path) -PathType Leaf)) {
        Install-BuildFile (Get-BuildPackage $entry.source $entry.sha256) $entry.path
    }
}

if ($Platform -eq 'x64') {
    $steamLib = 'runtime/lib/x64/steam_api64.lib'
    if (!(Test-Path -LiteralPath (Join-Path $SourceRoot $steamLib) -PathType Leaf)) {
        $package = Get-BuildPackage 'https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/0759e2e8e179d5352d81d0d4aaded72c1704b7a9/src/lib/public/x64/steam_api64.lib' '6e31c035783b63bd0865fd0bbe32f850de100b8cc04635955d7c5d331a5c5398'
        Install-BuildFile $package $steamLib
    }

    $steamRuntime = "$runtimeDependencies/steam_api64.dll"
    if (!(Test-Path -LiteralPath (Join-Path $SourceRoot $steamRuntime) -PathType Leaf)) {
        $package = Get-BuildPackage 'https://raw.githubusercontent.com/ValveSoftware/source-sdk-2013/0759e2e8e179d5352d81d0d4aaded72c1704b7a9/game/bin/x64/steam_api64.dll' 'a44e5537939ae4eebc69000589aa9b2437a667813a1657cc779198bae9b815a9'
        Install-BuildFile $package $steamRuntime
    }

    $audioDlls = @('phonon.dll', 'GPUUtilities.dll', 'TrueAudioNext.dll')
    $audioMissing = $audioDlls | Where-Object { !(Test-Path -LiteralPath (Join-Path $SourceRoot "$runtimeDependencies/$_") -PathType Leaf) }
    if ($audioMissing) {
        $package = Get-BuildPackage 'https://github.com/ValveSoftware/steam-audio/releases/download/v4.8.1/steamaudio_4.8.1.zip' '4a0aa5ec1176f38f0b0993a37c2259d9e86f27e22d5e24f83ec4c3cb9a1d5449'
        foreach ($dll in $audioMissing) {
            Install-ZipEntry $package "steamaudio/lib/windows-x64/$dll" "$runtimeDependencies/$dll"
        }
    }

    if ($Configuration -eq 'Release') {
        $sdk = 'game/shared/terror/Nakama/SDK'
        $kit = 'win-x64-MinSizeRel'
        $required = @('lib/nakama-sdk.dll', 'lib/nakama-sdk.lib', 'include/nakama-cpp/ClientFactory.h')
        $missing = $required | Where-Object { !(Test-Path -LiteralPath (Join-Path $SourceRoot "$sdk/$kit/$_") -PathType Leaf) }
        if ($missing) {
            $package = Get-BuildPackage "https://github.com/heroiclabs/nakama-cpp/releases/download/v2.9.0/$kit.zip" 'b1685757cb2fd6f9f81a1086bfd438eb309d8e163bb46b949c826e92475a7f88'
            $zip = [IO.Compression.ZipFile]::OpenRead($package)
            try {
                foreach ($entry in $zip.Entries | Where-Object { $_.Name -and $_.FullName.StartsWith("$kit/") }) {
                    Install-BuildFile -RelativePath "$sdk/$($entry.FullName)" -ZipEntry $entry
                }
            } finally {
                $zip.Dispose()
            }
        }
    }
} else {
    Install-SteamWin32ImportLibrary
    foreach ($component in @('avcodec', 'avformat', 'avutil', 'swresample', 'swscale')) {
        $inputFolder = Join-Path $SourceRoot "thirdparty/ffmpeg/build-Win32/lib$component"
        Install-BuildFile (Join-Path $inputFolder "$component.lib") "thirdparty/ffmpeg/Win32/lib/$component.lib"
    }
}

Write-Host "Dependencias de compilacion preparadas para $Platform / $Configuration."
