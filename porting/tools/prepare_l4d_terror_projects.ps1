[CmdletBinding()]
param(
    [string]$L4DSourceRoot = 'C:\Users\GUSTAVO POLONIO\Downloads\l4d2'
)

$ErrorActionPreference = 'Stop'
$RepoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$L4DSourceRoot = [IO.Path]::GetFullPath($L4DSourceRoot)

function Remove-VpcBlock {
    param(
        [Parameter(Mandatory)][string]$Text,
        [Parameter(Mandatory)][string]$BlockName,
        [scriptblock]$Predicate = { param($BlockText) $true }
    )

    $pattern = '(?im)^[\t ]*\$' + [regex]::Escape($BlockName) + '\b[^\r\n]*\r?\n?'
    $matches = [regex]::Matches($Text, $pattern)
    for ($matchIndex = $matches.Count - 1; $matchIndex -ge 0; $matchIndex--) {
        $match = $matches[$matchIndex]
        $open = $Text.IndexOf('{', $match.Index + $match.Length)
        if ($open -lt 0) { continue }

        $depth = 0
        $end = -1

        for ($i = $open; $i -lt $Text.Length; $i++) {
            $c = $Text[$i]
            if ($c -eq '{') { $depth++ }
            elseif ($c -eq '}') {
                $depth--
                if ($depth -eq 0) { $end = $i; break }
            }
        }

        if ($end -lt 0) { throw "Unbalanced VPC block '$BlockName'." }
        $blockText = $Text.Substring($match.Index, $end - $match.Index + 1)
        if (& $Predicate $blockText) {
            $removeStart = $match.Index
            while ($removeStart -gt 0 -and $Text[$removeStart - 1] -ne "`n") { $removeStart-- }
            $removeEnd = $end + 1
            if ($removeEnd -lt $Text.Length -and $Text[$removeEnd] -eq "`r") { $removeEnd++ }
            if ($removeEnd -lt $Text.Length -and $Text[$removeEnd] -eq "`n") { $removeEnd++ }
            $Text = $Text.Remove($removeStart, $removeEnd - $removeStart)
        }
    }
    return $Text
}

function Insert-AfterFirstMatch {
    param(
        [Parameter(Mandatory)][string]$Text,
        [Parameter(Mandatory)][string]$Pattern,
        [Parameter(Mandatory)][string]$Addition
    )
    $match = [regex]::Match($Text, $Pattern)
    if (-not $match.Success) { return $Text }
    return $Text.Remove($match.Index, $match.Length).Insert($match.Index, $match.Value + $Addition + "`r`n")
}

function Set-BaseVpc {
    param(
        [string]$SourceRelativePath,
        [string]$DestinationRelativePath,
        [string]$GeneratedProtoDirectory
    )

    $sourcePath = Join-Path $L4DSourceRoot $SourceRelativePath
    if (-not (Test-Path -LiteralPath $sourcePath -PathType Leaf)) {
        throw "L4D base VPC missing: $sourcePath"
    }

    $text = [IO.File]::ReadAllText($sourcePath)
    $text = [regex]::Replace($text, '(?im)^\s*\$Macro\s+OUTBINDIR\s+"[^"]*"[^\r\n]*', '$$Macro OUTBINDIR "$SRCDIR/runtime/left4dead3/bin"')
    $text = [regex]::Replace($text, '(?im)^\s*\$Macro\s+OUTCEGDIR[^\r\n]*(\r?\n)?', '')
    $text = [regex]::Replace($text, '(?im)^\s*\$include\s+"\$SRCDIR\\vpc_scripts\\source_video_base\.vpc"[^\r\n]*(\r?\n)?', '')
    $text = [regex]::Replace($text, '(?im)^\s*\$Include\s+"\$SRCDIR\\game\\protobuf_include\.vpc"[^\r\n]*(\r?\n)?', '')

    if ($text -notmatch '(?im)^\s*\$Macro\s+GENERATED_PROTO_DIR') {
        $text = [regex]::Replace(
            $text,
            '(?im)^(\s*\$Macro\s+OUTBINDIR[^\r\n]*\r?\n)',
            ('$1$$Macro GENERATED_PROTO_DIR "' + $GeneratedProtoDirectory + '"' + "`r`n"),
            1
        )
    }

    $protoIncludes = @(
        '$Include "$SRCDIR\vpc_scripts\protobuf_builder.vpc"',
        '$Include "$SRCDIR\vpc_scripts\netmessages_include.vpc"',
        '$Include "$SRCDIR\vpc_scripts\networkbasetypes_include.vpc"'
    ) -join "`r`n"
    if ($text -notmatch '(?im)^\s*\$Include\s+"\$SRCDIR\\vpc_scripts\\protobuf_builder\.vpc"') {
        $text = Insert-AfterFirstMatch -Text $text -Pattern '(?im)^\s*\$include\s+"\$SRCDIR\\vpc_scripts\\source_dll_base\.vpc"[^\r\n]*\r?\n' -Addition $protoIncludes
    }

    $destination = Join-Path $RepoRoot $DestinationRelativePath
    [IO.File]::WriteAllText($destination, $text, [Text.UTF8Encoding]::new($false))
    return [pscustomobject]@{
        source = $SourceRelativePath
        destination = $DestinationRelativePath
        sha256 = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    }
}

function Set-ProjectVpc {
    param(
        [string]$SourceRelativePath,
        [string]$DestinationRelativePath,
        [ValidateSet('Client', 'Server')][string]$Kind
    )

    $sourcePath = Join-Path $L4DSourceRoot $SourceRelativePath
    if (-not (Test-Path -LiteralPath $sourcePath -PathType Leaf)) {
        throw "L4D project VPC missing: $sourcePath"
    }

    $text = [IO.File]::ReadAllText($sourcePath)
    $text = $text.Replace('$Macro GAMENAME "left4dead2"', '$Macro GAMENAME "left4dead3"')

    if ($Kind -eq 'Client') {
        $requiredClientFiles = @(
            'game\shared\terror\Nakama\Nakama.cpp',
            'game\shared\terror\Nakama\Nakama.h',
            'game\shared\terror\Nakama\NakamaConfig.h',
            'game\shared\terror\Nakama\SDK\win-x64-MinSizeRel\include\nakama-cpp\ClientFactory.h',
            'game\shared\terror\Nakama\SDK\win-x64-MinSizeRel\lib\nakama-sdk.lib',
            'game\shared\terror\TerrorViewModelActivities.inc',
            'game\shared\terror\TerrorSurvivorMeleeActivities.inc'
        )
        $missingClientFiles = @($requiredClientFiles | Where-Object { -not (Test-Path -LiteralPath (Join-Path $RepoRoot $_) -PathType Leaf) })
        if ($missingClientFiles.Count -gt 0) {
            throw "Required TERROR client VPC sources/dependencies are missing: $($missingClientFiles -join ', ')"
        }
        $text = $text.Replace('client_base.vpc', 'client_base_terror.vpc')
        $text = $text.Replace('Client (Left 4 Dead 2)', 'Client (Terror)')

        foreach ($eventName in @('PreBuildEvent', 'PreLinkEvent', 'PostBuildEvent')) {
            $text = Remove-VpcBlock -Text $text -BlockName $eventName
        }
        $text = Remove-VpcBlock -Text $text -BlockName 'Linker' -Predicate {
            param($blockText)
            $blockText -match '(?i)ceglib|functionorder|\\ceg\\|/ceg/'
        }

        $text = [regex]::Replace($text, '(?im)^\s*\$Macro\s+CEGGUID[^\r\n]*(\r?\n)?', '')
        $text = [regex]::Replace($text, '(?im)^\s*\$PreprocessorDefinitions[^\r\n]*USE_CEG[^\r\n]*(\r?\n)?', '')
        $text = [regex]::Replace($text, '(?im)^\s*[^\r\n]*(?:ceglib\.lib|mingle\.exe|drmpe|CRCCHECK|valve_p4_edit|FunctionOrder|OUTCEGDIR|CEGGUID|USE_CEG)[^\r\n]*(\r?\n)?', '')
        $text = [regex]::Replace($text, '(?im)(\$BASE;CSTRIKE_DLL;TERROR;TERRORANIMSTATE)(")', '$1;NEXT_BOT$2')

        $externalIncludes = @(
            '$Include "$SRCDIR\external\external.vpc"',
            '$Include "$SRCDIR\external\$EXTERNALCRYPTOPP\external_cryptopp.vpc"'
        ) -join "`r`n"
        if ($text -notmatch '(?im)^\s*\$Include\s+"\$SRCDIR\\external\\external\.vpc"') {
            $text = Insert-AfterFirstMatch -Text $text -Pattern '(?im)^\s*\$Include\s+"(?:\$SRCDIR\\game\\client\\)?client_base_terror\.vpc"[^\r\n]*\r?\n' -Addition $externalIncludes
        }

        $nakamaConfiguration = @'
$Configuration "Release"
{
    $Compiler [$WIN64]
    {
        $AdditionalIncludeDirectories "$BASE;$SRCDIR\game\shared\terror\Nakama\SDK\win-x64-MinSizeRel\include"
        $PreprocessorDefinitions "$BASE;USE_NAKAMA"
    }
    $Linker [$WIN64]
    {
        $AdditionalLibraryDirectories "$BASE;$SRCDIR\game\shared\terror\Nakama\SDK\win-x64-MinSizeRel\lib"
        $AdditionalDependencies "$BASE $SRCDIR\game\shared\terror\Nakama\SDK\win-x64-MinSizeRel\lib\nakama-sdk.lib"
    }
}
'@
        $nakamaProject = @'
    $Folder "Terror\Nakama"
    {
        $File "$SRCDIR\game\shared\terror\Nakama\Nakama.cpp" [$WIN64]
        {
            $Configuration "Debug"
            {
                $ExcludedFromBuild "Yes"
            }
            $Configuration "Release"
            {
                $Compiler
                {
                    $Create/UsePrecompiledHeader "Not Using Precompiled Headers"
                    $AdditionalOptions "/std:c++17 /EHsc"
                }
            }
        }
        $File "$SRCDIR\game\shared\terror\Nakama\Nakama.h" [$WIN64]
        $File "$SRCDIR\game\shared\terror\Nakama\NakamaConfig.h" [$WIN64]
    }
    $Folder "Terror Activity Includes"
    {
        $File "$SRCDIR\game\shared\terror\TerrorViewModelActivities.inc"
        $File "$SRCDIR\game\shared\terror\TerrorSurvivorMeleeActivities.inc"
    }
'@
        if ($text -notmatch '(?i)USE_NAKAMA') {
            $insertAt = $text.IndexOf('$Project')
            if ($insertAt -lt 0) { throw 'Client VPC has no project block for Nakama insertion.' }
            $text = $text.Insert($insertAt, $nakamaConfiguration + "`r`n`r`n")
        }
        if ($text -notmatch '(?i)Nakama\\Nakama\.cpp') {
            $projectStart = $text.IndexOf('$Project')
            $projectEnd = [regex]::Matches($text, '(?m)^}\s*$') |
                Where-Object { $_.Index -gt $projectStart } | Select-Object -First 1
            if ($null -eq $projectEnd) { throw 'Client VPC main project block has no closing brace.' }
            $text = $text.Insert($projectEnd.Index, "`r`n" + $nakamaProject + "`r`n")
        }
    }
    else {
        $text = $text.Replace('server_base.vpc', 'server_base_terror.vpc')
        $text = $text.Replace('server (Left 4 Dead 2)', '$SPROJ')
        $text = $text.Replace('$BASE;BOTS;CSTRIKE_DLL;TERROR;TERRORANIMSTATE', '$BASE;BOTS;CSTRIKE_DLL;TERROR;TERRORANIMSTATE;NEXT_BOT')

        $externalIncludes = @(
            '$Include "$SRCDIR\external\external.vpc"',
            '$Include "$SRCDIR\external\$EXTERNALCRYPTOPP\external_cryptopp.vpc"'
        ) -join "`r`n"
        if ($text -notmatch '(?im)^\s*\$Include\s+"\$SRCDIR\\external\\external\.vpc"') {
            $text = Insert-AfterFirstMatch -Text $text -Pattern '(?im)^\s*\$Include\s+"(?:\$SRCDIR\\game\\server\\)?server_base_terror\.vpc"[^\r\n]*\r?\n' -Addition $externalIncludes
        }
    }

    $destination = Join-Path $RepoRoot $DestinationRelativePath
    [IO.File]::WriteAllText($destination, $text, [Text.UTF8Encoding]::new($false))
    return [pscustomobject]@{
        source = $SourceRelativePath
        destination = $DestinationRelativePath
        sha256 = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash
    }
}

if (-not (Test-Path -LiteralPath (Join-Path $L4DSourceRoot 'game\client\client_left4dead2.vpc'))) {
    throw "The selected source folder is not an L4D2 source tree: $L4DSourceRoot"
}

$records = [System.Collections.Generic.List[object]]::new()
$records.Add((Set-BaseVpc -SourceRelativePath 'game\client\client_base.vpc' -DestinationRelativePath 'game\client\client_base_terror.vpc' -GeneratedProtoDirectory '$SRCDIR/game/client/generated_proto_terror'))
$records.Add((Set-BaseVpc -SourceRelativePath 'game\server\server_base.vpc' -DestinationRelativePath 'game\server\server_base_terror.vpc' -GeneratedProtoDirectory '$SRCDIR/game/server/generated_proto_terror'))
$records.Add((Set-ProjectVpc -SourceRelativePath 'game\client\client_left4dead2.vpc' -DestinationRelativePath 'game\client\client_terror.vpc' -Kind Client))
$records.Add((Set-ProjectVpc -SourceRelativePath 'game\server\server_left4dead2.vpc' -DestinationRelativePath 'game\server\server_terror_native_inc.vpc' -Kind Server))

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$manifestPath = Join-Path $RepoRoot "porting\logs\l4d_vpc_project_migration_$stamp.json"
$manifest = [ordered]@{
    created = (Get-Date).ToString('o')
    source_root = $L4DSourceRoot
    project_files = $records
    csgo_macro = 'Defined only for VPC game CSGO by source_dll_base.vpc and source_lib_base.vpc'
    terror_macro = 'Defined by the L4D client/server project VPC files'
    ceg_removed = $true
    nakama_restored_and_registered = (Test-Path (Join-Path $RepoRoot 'game\shared\terror\Nakama\Nakama.cpp'))
}
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Output "Prepared L4D2 client/server VPC projects from $L4DSourceRoot"
Write-Output "Manifest: $manifestPath"
$records | Format-Table -AutoSize
