param(
    [Parameter(Mandatory=$true)][string]$Source,
    [Parameter(Mandatory=$true)][string]$Destination
)
$ErrorActionPreference = 'Stop'
$sourceText = [IO.File]::ReadAllText($Source)
$tokenPattern = '(?im)^[\t ]*"L4D360UI_(?:GFS_[^"\r\n]+|Nakama_[^"\r\n]+|Addon_(?:Search|NoResults)|AdvancedCategory_(?:Combat|Health|Voice|Lobby|SlotsLobby|InGame)|Environment(?:_(?:Default|Random|Day|Noon|Night|Rain))?|LobbyAdvanced_(?:PlayerVotes|KickVotes)|Access_LAN|Access_Tooltip_LAN|CampaignName_Unknown|Commentary_Explanation|GameSettings_Tooltip_Access_Disabled|InGameMainMenu_InviteAFriend_Disabled|LevelName_Unknown|MainMenu_PlayCoopWithSystemLink|MainMenu_StatsAndAchievements_Tip|My_Achievements(?:_Desc|_User)?)"[\t ]+"(?:\\.|[^"\\\r\n])*"'
$entries = [regex]::Matches($sourceText, $tokenPattern)
if ($entries.Count -eq 0) { throw "No deployable localization tokens in $Source" }
if (-not [IO.File]::Exists($Destination)) {
    # The source is the complete language file tracked by the port.
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent ([IO.Path]::GetFullPath($Destination))))
    [IO.File]::Copy($Source, $Destination)
    return
}
$bytes = [IO.File]::ReadAllBytes($Destination)
$text = [IO.File]::ReadAllText($Destination)
# Merge only the selected UI tokens into the complete native language file.
$oldPattern = '(?m)^[\t ]*"GFS_[^"\r\n]+"[\t ]+"(?:\\.|[^"\\\r\n])*"[\t ]*'
$text = [regex]::Replace($text, $oldPattern, '')
$missing = [Collections.Generic.List[string]]::new()
foreach ($entry in $entries) {
    $key = [regex]::Match($entry.Value, '"([^"]+)"').Groups[1].Value
    $pattern = '(?im)^[\t ]*"' + [regex]::Escape($key) + '"[\t ]+"(?:\\.|[^"\\\r\n])*"(?:[\t ]*\[\$X360\])?'
    $existing = [regex]::Matches($text, $pattern)
    if ($existing.Count -gt 1) { throw "Duplicate localization token $key in $Destination" }
    if ($existing.Count -eq 1) {
        $match = $existing[0]
        $text = $text.Remove($match.Index, $match.Length).Insert($match.Index, $entry.Value)
    } else {
        $missing.Add($entry.Value)
    }
}
$depth = 0
$tokenDepth = -1
$expectTokens = $false
$insertAt = -1
$lexemes = [regex]::Matches($text, '"(?:\\.|[^"\\])*"|//[^\r\n]*|/\*[\s\S]*?\*/|[{}]')
foreach ($lexeme in $lexemes) {
    $value = $lexeme.Value
    if ($value.StartsWith('//') -or $value.StartsWith('/*')) { continue }
    if ($value -ieq '"Tokens"') { $expectTokens = $true; continue }
    if ($value -eq '{') {
        ++$depth
        if ($expectTokens) { $tokenDepth = $depth; $expectTokens = $false }
    } elseif ($value -eq '}') {
        if ($depth -eq $tokenDepth) { $insertAt = $lexeme.Index; break }
        --$depth
    }
}
if ($insertAt -lt 0) { throw "No Tokens block in $Destination" }
$block = "`r`n" + ($missing -join "`r`n") + "`r`n"
$merged = if ($missing.Count) { $text.Insert($insertAt, $block) } else { $text }
# Keep the native file's encoding/BOM. The game ships UTF-16LE language resources.
$encoding = if ($bytes.Length -ge 2 -and $bytes[0] -eq 255 -and $bytes[1] -eq 254) {
    [Text.UnicodeEncoding]::new($false, $true)
} elseif ($bytes.Length -ge 2 -and $bytes[0] -eq 254 -and $bytes[1] -eq 255) {
    [Text.UnicodeEncoding]::new($true, $true)
} else {
    [Text.UTF8Encoding]::new($bytes.Length -ge 3 -and $bytes[0] -eq 239 -and $bytes[1] -eq 187 -and $bytes[2] -eq 191)
}
if ($merged -ne [IO.File]::ReadAllText($Destination)) { [IO.File]::WriteAllText($Destination, $merged, $encoding) }

