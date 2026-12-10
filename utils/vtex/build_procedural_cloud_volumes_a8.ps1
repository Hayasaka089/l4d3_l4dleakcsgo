[CmdletBinding()]
param(
    [string]$VtexExe = 'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2\bin\vtex.exe',
    [string]$VProject = 'C:\Program Files (x86)\Steam\steamapps\common\Left 4 Dead 2\left4dead2',
    [string]$TempRoot,
    [switch]$Install
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$WorkspaceRoot = Split-Path -Parent $RepoRoot
$GameRoot = Join-Path $RepoRoot 'runtime\left4dead3'
$SourceDir = Join-Path $GameRoot 'materialsrc\procedural'
$RuntimeOutputDir = Join-Path $GameRoot 'materials\procedural'
if ([string]::IsNullOrWhiteSpace($TempRoot)) {
    $TempRoot = Join-Path $WorkspaceRoot 'artifacts\procedural_sky_a8_build_20261209'
}
$TempRoot = [IO.Path]::GetFullPath($TempRoot)
$StageRoot = Join-Path $TempRoot 'materialsrc'
$OutputDir = Join-Path $TempRoot 'materials\procedural'

if (!(Test-Path -LiteralPath $VtexExe -PathType Leaf)) { throw "VTex executable not found: $VtexExe" }
if (!(Test-Path -LiteralPath $SourceDir -PathType Container)) { throw "Material source directory not found: $SourceDir" }
if (!(Test-Path -LiteralPath $VProject -PathType Container)) { throw "VPROJECT directory not found: $VProject" }

New-Item -ItemType Directory -Force -Path $StageRoot, $OutputDir | Out-Null

function Stage-Volume([string]$Name, [int]$SliceCount, [int]$SliceDimension) {
    $stageDir = Join-Path $StageRoot $Name
    New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
    Copy-Item -LiteralPath (Join-Path $SourceDir "$Name.txt") -Destination (Join-Path $stageDir "$Name.txt") -Force

    $scriptText = Get-Content -LiteralPath (Join-Path $stageDir "$Name.txt") -Raw
    if ($scriptText -match '(?im)^\s*numchannels\s+') { throw "$Name.txt must not set numchannels; that path whitens unused channels before I8 conversion." }
    if ($scriptText -notmatch '(?im)^\s*stripcolorchannel\s+1\s*;?\s*$') { throw "$Name.txt must contain 'stripcolorchannel 1;' for A8." }

    for ($slice = 0; $slice -lt $SliceCount; $slice++) {
        $fileName = '{0}_z{1:D3}.tga' -f $Name, $slice
        $sourcePath = Join-Path $SourceDir $fileName
        if (!(Test-Path -LiteralPath $sourcePath -PathType Leaf)) { throw "Missing TGA slice: $sourcePath" }

        $bytes = [IO.File]::ReadAllBytes($sourcePath)
        if ($bytes.Length -lt 18) { throw "Invalid TGA header: $sourcePath" }
        $idLength = [int]$bytes[0]
        $colorMapType = [int]$bytes[1]
        $imageType = [int]$bytes[2]
        $width = [BitConverter]::ToUInt16($bytes, 12)
        $height = [BitConverter]::ToUInt16($bytes, 14)
        $pixelDepth = [int]$bytes[16]
        $alphaBits = [int]($bytes[17] -band 0x0F)
        if ($colorMapType -ne 0 -or $imageType -ne 2 -or $width -ne $SliceDimension -or $height -ne $SliceDimension -or $pixelDepth -ne 32 -or $alphaBits -ne 8) {
            throw "Unexpected TGA layout in $fileName (type=$imageType, map=$colorMapType, ${width}x${height}, bpp=$pixelDepth, alphaBits=$alphaBits)."
        }

        # Generator slices are 32-bit BGRA grayscale. Preserve RGB and place R in A for IMAGE_FORMAT_A8.
        $pixelOffset = 18 + $idLength
        $pixelCount = $width * $height
        for ($pixel = 0; $pixel -lt $pixelCount; $pixel++) {
            $index = $pixelOffset + ($pixel * 4)
            if ($bytes[$index] -ne $bytes[$index + 1] -or $bytes[$index + 1] -ne $bytes[$index + 2]) {
                throw "Expected grayscale RGB source slice; found differing channels in $fileName at pixel $pixel."
            }
            $bytes[$index + 3] = $bytes[$index + 2]
        }
        [IO.File]::WriteAllBytes((Join-Path $stageDir $fileName), $bytes)
    }
}

function Assert-A8Vtf([string]$Path, [int]$Dimension, [int]$MipCount, [int]$ExpectedSize) {
    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { throw "VTF not generated: $Path" }
    $bytes = [IO.File]::ReadAllBytes($Path)
    if ([Text.Encoding]::ASCII.GetString($bytes, 0, 3) -ne 'VTF') { throw "Invalid VTF signature: $Path" }
    $major = [int]$bytes[4]
    $minor = [int]$bytes[8]
    $headerSize = [BitConverter]::ToUInt32($bytes, 12)
    $width = [BitConverter]::ToUInt16($bytes, 16)
    $height = [BitConverter]::ToUInt16($bytes, 18)
    $format = [BitConverter]::ToUInt32($bytes, 52)
    $mips = [int]$bytes[56]
    $depth = [BitConverter]::ToUInt16($bytes, 63)
    if ($major -ne 7 -or $minor -ne 4 -or $headerSize -ne 104 -or $width -ne $Dimension -or $height -ne $Dimension -or $depth -ne $Dimension -or $format -ne 8 -or $mips -ne $MipCount -or $bytes.Length -ne $ExpectedSize) {
        throw "A8 VTF validation failed for $Path (version=$major.$minor header=$headerSize size=${width}x${height}x${depth} format=$format mips=$mips bytes=$($bytes.Length))."
    }
    return [pscustomobject]@{
        Path = $Path
        Width = $width
        Height = $height
        Depth = $depth
        HighResImageFormat = $format
        MipCount = $mips
        Bytes = $bytes.Length
        SHA256 = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    }
}

Stage-Volume -Name 'cloud_shape' -SliceCount 128 -SliceDimension 128
Stage-Volume -Name 'cloud_erosion' -SliceCount 32 -SliceDimension 32

$oldVProject = $env:VPROJECT
$oldGame = $env:GAME
try {
    $env:VPROJECT = $VProject
    $env:GAME = $VProject
    foreach ($name in @('cloud_shape', 'cloud_erosion')) {
        $stageDir = Join-Path $StageRoot $name
        Push-Location $stageDir
        try {
            $vtexOutput = & $VtexExe '-outdir' $OutputDir '-nopause' "$name.txt" 2>&1
            $exitCode = $LASTEXITCODE
            $vtexOutput | Out-File -LiteralPath (Join-Path $TempRoot "$name.vtex.log") -Encoding UTF8
            if ($exitCode -ne 0) { throw "VTex failed for $name with exit code $exitCode. See $TempRoot\$name.vtex.log" }
            if (($vtexOutput -join "`n") -notmatch 'SUCCESS:\s*Vtf file created') { throw "VTex did not report successful output for $name. See $TempRoot\$name.vtex.log" }
        }
        finally { Pop-Location }
    }
}
finally {
    if ($null -eq $oldVProject) { Remove-Item Env:VPROJECT -ErrorAction SilentlyContinue } else { $env:VPROJECT = $oldVProject }
    if ($null -eq $oldGame) { Remove-Item Env:GAME -ErrorAction SilentlyContinue } else { $env:GAME = $oldGame }
}

$shape = Assert-A8Vtf -Path (Join-Path $OutputDir 'cloud_shape.vtf') -Dimension 128 -MipCount 8 -ExpectedSize 2396977
$erosion = Assert-A8Vtf -Path (Join-Path $OutputDir 'cloud_erosion.vtf') -Dimension 32 -MipCount 6 -ExpectedSize 37681
$manifest = @($shape, $erosion) | Format-List | Out-String
Set-Content -LiteralPath (Join-Path $TempRoot 'a8_manifest.txt') -Value $manifest -Encoding UTF8
$shape
$erosion

if ($Install) {
    New-Item -ItemType Directory -Force -Path $RuntimeOutputDir | Out-Null
    $backupDir = Join-Path $TempRoot 'runtime_backup_before_install'
    New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
    foreach ($name in @('cloud_shape.vtf', 'cloud_erosion.vtf')) {
        $existing = Join-Path $RuntimeOutputDir $name
        if (Test-Path -LiteralPath $existing -PathType Leaf) {
            Copy-Item -LiteralPath $existing -Destination (Join-Path $backupDir $name) -Force
        }
    }
    Copy-Item -LiteralPath (Join-Path $OutputDir 'cloud_shape.vtf') -Destination (Join-Path $RuntimeOutputDir 'cloud_shape.vtf') -Force
    Copy-Item -LiteralPath (Join-Path $OutputDir 'cloud_erosion.vtf') -Destination (Join-Path $RuntimeOutputDir 'cloud_erosion.vtf') -Force
    Write-Output 'Installed A8 VTFs into runtime/left4dead3/materials/procedural. Steam L4D2 files were not modified.'
}
else {
    Write-Output "Validation only; runtime unchanged. Re-run with -Install to install into $RuntimeOutputDir."
}
