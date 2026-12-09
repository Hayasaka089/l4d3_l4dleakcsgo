[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidatePattern('^[a-zA-Z0-9_]+$')]
    [string[]]$Maps,
    [ValidateSet('preview','balanced','final')][string]$Profile = 'final',
    [ValidateSet('auto','background','throughput')][string]$Resources = 'auto',
    [ValidateRange(1,64)][int]$Threads,
    [switch]$Install
)
$ErrorActionPreference = 'Stop'
$sourceRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$workspaceRoot = [IO.Path]::GetFullPath((Join-Path $sourceRoot '..'))
$stateRoot = Join-Path $sourceRoot 'porting/l4d2_maps'
if (Test-Path -LiteralPath (Join-Path $stateRoot 'PAUSED_BY_USER')) {
    throw 'Builds are paused. Resume explicitly before starting another build.'
}
$python = Join-Path $env:USERPROFILE '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
$scriptPath = Join-Path $sourceRoot 'porting/tools/run_l4d2_queue.py'
$arguments = @(('"'+$scriptPath+'"'), '--profile', $Profile, '--resources', $Resources)
if ($Threads) { $arguments += @('--threads', [string]$Threads) }
if ($Install) { $arguments += '--install' }
$arguments += @('--only') + $Maps
$launchRoot = Join-Path $stateRoot ('launches/' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $launchRoot -Force | Out-Null
# The child owns its persistent queue lock and logs. It does not depend on a
# terminal tool session remaining open. No game process is closed or restarted.
$child = Start-Process -FilePath $python -ArgumentList $arguments -WorkingDirectory $workspaceRoot `
    -WindowStyle Hidden -RedirectStandardOutput (Join-Path $launchRoot 'stdout.log') `
    -RedirectStandardError (Join-Path $launchRoot 'stderr.log') -PassThru
@{ pid=$child.Id; maps=$Maps; profile=$Profile; resources=$Resources; threads=$Threads;
   install=[bool]$Install; started=[DateTimeOffset]::UtcNow.ToUnixTimeSeconds() } |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $launchRoot 'launch.json') -Encoding utf8
Write-Output "Map build launched (PID $($child.Id)); logs: $launchRoot"
