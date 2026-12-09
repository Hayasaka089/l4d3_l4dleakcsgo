param([switch]$RuntimeOnly)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$stage = Join-Path $root 'porting/daynight_model_light_followup_release_20261205'
$manifest = @((Get-Content (Join-Path $stage 'manifest.json') -Raw | ConvertFrom-Json) | ForEach-Object { $_ })
$expected = @('bin/x64/shaderapidx9.dll','bin/x64/stdshader_dx9.dll','left4dead3/bin/x64/client.dll','platform/shaders/src/phong_vs20.fxc','platform/shaders/src/terror_vertexlit_and_unlit_generic_vs20.fxc','platform/shaders/src/vertexlit_and_unlit_generic_bump_vs20.fxc','platform/shaders/src/vertexlit_and_unlit_generic_vs20.fxc')
if ($manifest.Count -ne $expected.Count) { throw 'Invalid release manifest' }
foreach ($path in $expected) {
    $entry = @($manifest | Where-Object {$_.path -eq $path})
    if ($entry.Count -ne 1 -or (Get-FileHash -LiteralPath (Join-Path $stage $path) -Algorithm SHA256).Hash -ne $entry[0].sha256) { throw "Invalid release file: $path" }
}
$runtime = Join-Path $root 'runtime'
$game = (Resolve-Path (Join-Path $root '../game')).Path
$targets = if ($RuntimeOnly) { @($runtime) } else { @($runtime,$game) }
$processes = @(Get-Process left4dead3,left4dead3_dedicated,srcds -ErrorAction SilentlyContinue)
if ($processes.Count -gt 0 -and (-not $RuntimeOnly -or @($processes | Where-Object { -not $_.Path -or $_.Path.StartsWith($runtime + '\',[StringComparison]::OrdinalIgnoreCase) }).Count -gt 0)) { throw 'Close the game/dedicated server before installing. No files changed.' }
$backup = Join-Path $root ('porting/daynight_model_light_followup_deploy_backup_' + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
$plan = @(foreach ($target in $targets) {
    foreach ($entry in $manifest) {
        $dest = Join-Path $target $entry.path
        if (-not (Test-Path (Split-Path $dest) -PathType Container)) { throw "Missing destination directory: $dest" }
        $old = Test-Path -LiteralPath $dest -PathType Leaf
        $saved = Join-Path (Join-Path $backup (Split-Path $target -Leaf)) $entry.path
        if ($old) {
            New-Item -ItemType Directory -Force (Split-Path $saved) | Out-Null
            Copy-Item -LiteralPath $dest -Destination $saved
            if ((Get-FileHash -LiteralPath $dest).Hash -ne (Get-FileHash -LiteralPath $saved).Hash) { throw "Backup mismatch: $dest" }
        }
        [pscustomobject]@{path=$entry.path;dest=$dest;old=$old;saved=$saved;sha256=$entry.sha256}
    }
})
$plan | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $backup 'manifest.json')
$changed = @()
try {
    foreach ($item in $plan) {
        $changed += $item
        Copy-Item -LiteralPath (Join-Path $stage $item.path) -Destination $item.dest -Force
        if ((Get-FileHash -LiteralPath $item.dest).Hash -ne $item.sha256) { throw "Deployment hash mismatch: $($item.dest)" }
    }
} catch {
    foreach ($item in $changed) {
        if ($item.old) { Copy-Item -LiteralPath $item.saved -Destination $item.dest -Force }
        elseif (Test-Path -LiteralPath $item.dest) { Remove-Item -LiteralPath $item.dest -Force }
    }
    throw
}
Write-Output "Verified installation: $($plan.Count) files. Backup: $backup"



