[CmdletBinding()]
param(
    [string]$L4DSourceRoot = 'C:\Users\GUSTAVO POLONIO\Downloads\l4d2',
    [switch]$PlanOnly
)

$ErrorActionPreference = 'Stop'
$RepoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$L4DSourceRoot = [IO.Path]::GetFullPath($L4DSourceRoot)

if (-not (Test-Path -LiteralPath $L4DSourceRoot -PathType Container)) {
    throw "L4D source root not found: $L4DSourceRoot"
}

function Get-VpcReferences {
    param(
        [Parameter(Mandatory)][string]$Root,
        [Parameter(Mandatory)][string[]]$VpcPaths
    )

    $refs = [System.Collections.Generic.Dictionary[string,string]]::new(
        [System.StringComparer]::OrdinalIgnoreCase
    )

    foreach ($relativeVpc in $VpcPaths) {
        $vpcPath = Join-Path $Root $relativeVpc
        if (-not (Test-Path -LiteralPath $vpcPath -PathType Leaf)) {
            throw "Required L4D project file missing: $vpcPath"
        }

        $baseDirectory = Split-Path -Parent $vpcPath
        foreach ($line in [IO.File]::ReadLines($vpcPath)) {
            if ($line -match '^\s*-\s*\$File') { continue }
            if ($line -notmatch '^\s*\$File\s+"([^"]+)"') { continue }

            $rawPath = $Matches[1]
            if ($rawPath -match '^\$SRCDIR[\\/](.+)$') {
                $fullPath = Join-Path $Root ($Matches[1] -replace '/', '\')
            }
            elseif ($rawPath -match '^\$SRVSRCDIR[\\/](.+)$') {
                $fullPath = Join-Path (Join-Path $Root 'game\server') ($Matches[1] -replace '/', '\')
            }
            else {
                $fullPath = Join-Path $baseDirectory ($rawPath -replace '/', '\')
            }

            try { $fullPath = [IO.Path]::GetFullPath($fullPath) }
            catch { continue }

            $rootPrefix = $Root.TrimEnd('\') + '\'
            if (-not $fullPath.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
                continue
            }

            $relativePath = $fullPath.Substring($rootPrefix.Length)
            $refs[$relativePath] = $relativePath
        }
    }

    return $refs
}

$clientRefs = Get-VpcReferences -Root $L4DSourceRoot -VpcPaths @(
    'game\client\client_base.vpc',
    'game\client\client_left4dead2.vpc'
)
$serverRefs = Get-VpcReferences -Root $L4DSourceRoot -VpcPaths @(
    'game\server\server_base.vpc',
    'game\server\server_left4dead2.vpc'
)

$allRefs = [System.Collections.Generic.Dictionary[string,string]]::new(
    [System.StringComparer]::OrdinalIgnoreCase
)
foreach ($sourceSet in @($clientRefs, $serverRefs)) {
    foreach ($relativePath in $sourceSet.Keys) {
        $allRefs[$relativePath] = $relativePath
    }
}

$codeExtensions = @('.cpp', '.c', '.cc', '.h', '.hh', '.hpp', '.inl', '.inc')
$selected = @(
    $allRefs.Values |
        Where-Object {
            $_ -match '^game\\(client|server|shared)\\' -and
            $_ -notmatch '^game\\(client|server|shared)\\terror\\' -and
            [IO.Path]::GetExtension($_).ToLowerInvariant() -ne '.vpc'
        } |
        Sort-Object -Unique
)

$unchanged = 0
$wrapped = [System.Collections.Generic.List[object]]::new()
$copied = [System.Collections.Generic.List[object]]::new()
$scriptDifferences = [System.Collections.Generic.List[object]]::new()
$unsupportedDifferences = [System.Collections.Generic.List[object]]::new()
$missingSource = [System.Collections.Generic.List[string]]::new()

foreach ($relativePath in $selected) {
    $sourcePath = Join-Path $L4DSourceRoot $relativePath
    $targetPath = Join-Path $RepoRoot $relativePath

    if (-not (Test-Path -LiteralPath $sourcePath -PathType Leaf)) {
        $missingSource.Add($relativePath)
        continue
    }

    $extension = [IO.Path]::GetExtension($relativePath).ToLowerInvariant()
    if ($extension -eq '.nut') {
        if (Test-Path -LiteralPath $targetPath -PathType Leaf) {
            $sourceHash = (Get-FileHash -LiteralPath $sourcePath -Algorithm SHA256).Hash
            $targetHash = (Get-FileHash -LiteralPath $targetPath -Algorithm SHA256).Hash
            if ($sourceHash -ne $targetHash) {
                $scriptDifferences.Add([pscustomobject]@{
                    file = $relativePath
                    l4d_sha256 = $sourceHash
                    current_sha256 = $targetHash
                })
            }
        }
        elseif (-not $PlanOnly) {
            New-Item -ItemType Directory -Path (Split-Path -Parent $targetPath) -Force | Out-Null
            Copy-Item -LiteralPath $sourcePath -Destination $targetPath
            $copied.Add([pscustomobject]@{ file = $relativePath; sha256 = (Get-FileHash $targetPath -Algorithm SHA256).Hash })
        }
        else {
            $copied.Add([pscustomobject]@{ file = $relativePath; planned = $true })
        }
        continue
    }

    if ($extension -notin $codeExtensions) {
        $unsupportedDifferences.Add($relativePath)
        continue
    }

    if (-not (Test-Path -LiteralPath $targetPath -PathType Leaf)) {
        if (-not $PlanOnly) {
            New-Item -ItemType Directory -Path (Split-Path -Parent $targetPath) -Force | Out-Null
            Copy-Item -LiteralPath $sourcePath -Destination $targetPath
            $copied.Add([pscustomobject]@{ file = $relativePath; sha256 = (Get-FileHash $targetPath -Algorithm SHA256).Hash })
        }
        else {
            $copied.Add([pscustomobject]@{ file = $relativePath; planned = $true })
        }
        continue
    }

    $sourceHash = (Get-FileHash -LiteralPath $sourcePath -Algorithm SHA256).Hash
    $targetHash = (Get-FileHash -LiteralPath $targetPath -Algorithm SHA256).Hash
    if ($sourceHash -eq $targetHash) {
        $unchanged++
        continue
    }

    $directory = Split-Path -Parent $targetPath
    $stem = [IO.Path]::GetFileNameWithoutExtension($targetPath)
    $csgoPath = Join-Path $directory ($stem + '_csgo' + $extension)
    $l4dPath = Join-Path $directory ($stem + '_l4d' + $extension)

    if (Test-Path -LiteralPath $csgoPath -PathType Leaf) {
        if ((Get-FileHash -LiteralPath $csgoPath -Algorithm SHA256).Hash -ne $targetHash) {
            throw "Existing CSGO preservation copy differs from the current source: $csgoPath"
        }
    }
    if (Test-Path -LiteralPath $l4dPath -PathType Leaf) {
        if ((Get-FileHash -LiteralPath $l4dPath -Algorithm SHA256).Hash -ne $sourceHash) {
            throw "Existing L4D source copy differs from the retail source: $l4dPath"
        }
    }

    if (-not $PlanOnly) {
        if (-not (Test-Path -LiteralPath $csgoPath -PathType Leaf)) {
            Copy-Item -LiteralPath $targetPath -Destination $csgoPath
        }
        if (-not (Test-Path -LiteralPath $l4dPath -PathType Leaf)) {
            Copy-Item -LiteralPath $sourcePath -Destination $l4dPath
        }

        $csgoName = [IO.Path]::GetFileName($csgoPath)
        $l4dName = [IO.Path]::GetFileName($l4dPath)
        $wrapper = "#ifdef CSGO`r`n#include `"$csgoName`"`r`n#elif defined(TERROR)`r`n#include `"$l4dName`"`r`n#else`r`n#include `"$csgoName`"`r`n#endif`r`n"
        [IO.File]::WriteAllText($targetPath, $wrapper, [Text.UTF8Encoding]::new($false))
    }

    $wrapped.Add([pscustomobject]@{
        file = $relativePath
        csgo_copy = ($csgoPath.Substring($RepoRoot.Length + 1) -replace '\\', '/')
        l4d_copy = ($l4dPath.Substring($RepoRoot.Length + 1) -replace '\\', '/')
        current_sha256 = $targetHash
        l4d_sha256 = $sourceHash
    })
}

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$manifestPath = Join-Path $RepoRoot ("porting\logs\l4d_source_overlay_{0}.json" -f $(if ($PlanOnly) { 'plan_' + $stamp } else { 'manifest_' + $stamp }))
$manifest = [ordered]@{
    created = (Get-Date).ToString('o')
    source_root = $L4DSourceRoot
    repo_root = $RepoRoot
    plan_only = [bool]$PlanOnly
    l4d_project_reference_count = $allRefs.Count
    selected_game_reference_count = $selected.Count
    unchanged = $unchanged
    wrapped = $wrapped
    copied = $copied
    script_differences_requiring_vpc_selection = $scriptDifferences
    unsupported_differences = $unsupportedDifferences
    missing_source = $missingSource
}

if (-not $PlanOnly) {
    New-Item -ItemType Directory -Path (Split-Path -Parent $manifestPath) -Force | Out-Null
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
}

Write-Output ("PlanOnly={0} selected={1} unchanged={2} wrappers={3} copies={4} scripts={5} unsupported={6} missingSource={7}" -f `
    $PlanOnly, $selected.Count, $unchanged, $wrapped.Count, $copied.Count, $scriptDifferences.Count, $unsupportedDifferences.Count, $missingSource.Count)
Write-Output "Manifest: $manifestPath"
