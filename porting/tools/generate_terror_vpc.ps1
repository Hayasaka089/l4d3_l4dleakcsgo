[CmdletBinding()]
param(
    [string]$L4DSourceRoot = 'C:\Users\GUSTAVO POLONIO\Downloads\l4d2'
)

$ErrorActionPreference = 'Stop'
$RepoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$VpcExe = Join-Path $RepoRoot 'devtools\bin\vpc.exe'
$Definition = Join-Path $RepoRoot 'vpc_scripts\definitions\win32_2010.def'
$L4DDefinition = Join-Path $L4DSourceRoot 'vpc_scripts\definitions\win32_2010.def'
$LogDirectory = Join-Path $RepoRoot 'porting\logs'
$Win32LogPath = Join-Path $LogDirectory 'generate_terror_vpc.log'
$X64LogPath = Join-Path $LogDirectory 'generate_terror_vpc_x64.log'
$EngineWin32LogPath = Join-Path $LogDirectory 'generate_terror_engine_vpc.log'
$EngineX64LogPath = Join-Path $LogDirectory 'generate_terror_engine_vpc_x64.log'

if (-not (Test-Path -LiteralPath $VpcExe -PathType Leaf)) { throw "VPC executable missing: $VpcExe" }
if (-not (Test-Path -LiteralPath $Definition -PathType Leaf)) { throw "VPC definition file missing: $Definition" }
if (-not (Test-Path -LiteralPath $L4DDefinition -PathType Leaf)) { throw "Compatible L4D VPC definition file missing: $L4DDefinition" }
New-Item -ItemType Directory -Path $LogDirectory -Force | Out-Null

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$temporaryDefinition = Join-Path $env:TEMP "win32_2010_terror_$stamp.def"
$temporaryVpcBackup = Join-Path $env:TEMP "terror_vpc_compat_$stamp"
Copy-Item -LiteralPath $Definition -Destination $temporaryDefinition
New-Item -ItemType Directory -Path $temporaryVpcBackup -Force | Out-Null
$patchedVpcFiles = [System.Collections.Generic.List[string]]::new()

function Invoke-TerrorVpcGeneration {
    param(
        [Parameter(Mandatory)][string]$Label,
        [Parameter(Mandatory)][string[]]$Arguments,
        [Parameter(Mandatory)][string]$LogPath,
        [Parameter(Mandatory)][string[]]$RequiredOutputs
    )

    Push-Location $RepoRoot
    try {
        # The canonical .vcxproj is changed by consolidation without updating the VPC CRC.
        # Always regenerate a genuine single-architecture project before merging.
        & $VpcExe '/f' @Arguments *> $LogPath
        $vpcExitCode = $LASTEXITCODE
    }
    finally {
        Pop-Location
    }

    $missing = @($RequiredOutputs | Where-Object { -not (Test-Path -LiteralPath (Join-Path $RepoRoot $_) -PathType Leaf) })
    if ($vpcExitCode -ne 0) {
        $tail = if (Test-Path -LiteralPath $LogPath) { (Get-Content -LiteralPath $LogPath -Tail 80) -join "`n" } else { 'VPC log missing.' }
        $errorLines = @()
        if (Test-Path -LiteralPath $LogPath) {
            $errorLines = @(Get-Content -LiteralPath $LogPath | Where-Object { $_ -match '^\s*ERROR:' })
        }
        # VPC 2013 writes valid outputs, then reports this obsolete VS2010
        # registry-registration failure on machines that only have VS2022.
        $registryFailureText = 'Unable to open registry key Software\Microsoft\VisualStudio\10.0\Projects'
        $knownVS2010RegistryFailure = ($missing.Count -eq 0) -and ($errorLines.Count -eq 1) -and ($errorLines[0].Contains($registryFailureText))
        if (-not $knownVS2010RegistryFailure) {
            throw "$Label VPC generation failed with exit code $vpcExitCode. Missing outputs: $($missing -join ', '). Log: $LogPath`n$tail"
        }
        Write-Warning "$Label VPC generated all required outputs; ignored its legacy VS2010 registry-registration failure."
    }

    if ($missing.Count -gt 0) {
        throw "$Label VPC did not generate required outputs: $($missing -join ', '). Log: $LogPath"
    }
    Write-Output "$Label VPC generation succeeded. Log: $LogPath"
}

try {
    Copy-Item -LiteralPath $L4DDefinition -Destination $Definition -Force

    $vpcFiles = Get-ChildItem -LiteralPath $RepoRoot -Filter '*.vpc' -File -Recurse -Force |
        Where-Object {
            $_.FullName -notmatch '[\\/]porting[\\/](backups|logs)[\\/]' -and
            $_.FullName -notmatch '[\\/]runtime[\\/]' -and
            $_.FullName -notmatch '[\\/]game[\\/]left4dead3[\\/]'
        }
    foreach ($vpcFile in $vpcFiles) {
        $text = [IO.File]::ReadAllText($vpcFile.FullName)
        if ($text -notmatch '\$File_NoPCH|\$BuildOrderModifier') { continue }

        $relative = $vpcFile.FullName.Substring($RepoRoot.Length + 1)
        $backupPath = Join-Path $temporaryVpcBackup $relative
        New-Item -ItemType Directory -Path (Split-Path -Parent $backupPath) -Force | Out-Null
        Copy-Item -LiteralPath $vpcFile.FullName -Destination $backupPath
        $patchedVpcFiles.Add($vpcFile.FullName)

        $compatible = $text.Replace('$File_NoPCH', '$File')
        $compatible = [regex]::Replace($compatible, '(?im)^\s*\$BuildOrderModifier[^\r\n]*(?:\r?\n|$)', '')
        [IO.File]::WriteAllText($vpcFile.FullName, $compatible, [Text.UTF8Encoding]::new($false))
    }

    Invoke-TerrorVpcGeneration -Label 'Win32' `
        -Arguments @('/terror', '/define:TERROR', '+terror', '+terror_particles_server', '/mksln', 'l4d3_terror.sln') `
        -LogPath $Win32LogPath `
        -RequiredOutputs @('game\client\client_terror.vcxproj', 'game\server\server_terror.vcxproj', 'responselib\responselib_terror.vcxproj', 'particles_server\particles_server_terror.vcxproj')

    # Keep x64 VPC outputs separate; the consolidation step merges their real
    # architecture-specific settings into the canonical dual-platform projects.
    Invoke-TerrorVpcGeneration -Label 'x64' `
        -Arguments @('/win64', '/terror', '/define:TERROR', '+terror', '+terror_particles_server', '/mksln', 'l4d3_terror_x64.sln') `
        -LogPath $X64LogPath `
        -RequiredOutputs @('game\client\client_terror_win64.vcxproj', 'game\server\server_terror_win64.vcxproj', 'responselib\responselib_terror_win64.vcxproj', 'particles_server\particles_server_terror_win64.vcxproj')

    # The engine must compile with TERROR as well: IVModelInfo's TERROR-only
    # tail and CModelInfo::GetPhysics2VCollide must have the same ABI as client/server.
    Invoke-TerrorVpcGeneration -Label 'Engine Win32' `
        -Arguments @('/terror', '/define:TERROR', '+terror_engine_boot', '/mksln', 'l4d3_terror_engine.sln') `
        -LogPath $EngineWin32LogPath `
        -RequiredOutputs @('engine\engine_terror.vcxproj', 'filesystem\filesystem_stdio_terror.vcxproj', 'inputsystem\inputsystem_terror.vcxproj')

    Invoke-TerrorVpcGeneration -Label 'Engine x64' `
        -Arguments @('/win64', '/terror', '/define:TERROR', '+terror_engine_boot', '/mksln', 'l4d3_terror_engine_x64.sln') `
        -LogPath $EngineX64LogPath `
        -RequiredOutputs @('engine\engine_terror_win64.vcxproj', 'filesystem\filesystem_stdio_terror_win64.vcxproj', 'inputsystem\inputsystem_terror_win64.vcxproj')
}
finally {
    Copy-Item -LiteralPath $temporaryDefinition -Destination $Definition -Force
    Remove-Item -LiteralPath $temporaryDefinition -Force -ErrorAction SilentlyContinue
    foreach ($originalPath in $patchedVpcFiles) {
        $relative = $originalPath.Substring($RepoRoot.Length + 1)
        $backupPath = Join-Path $temporaryVpcBackup $relative
        if (Test-Path -LiteralPath $backupPath -PathType Leaf) {
            Copy-Item -LiteralPath $backupPath -Destination $originalPath -Force
        }
    }
    Remove-Item -LiteralPath $temporaryVpcBackup -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Output 'VPC Win32 and x64 project variants are ready. Run assemble_everything_terror.py to merge them into everything-terror.sln.'
