$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$gameScripts = Join-Path $repo '..\game\left4dead3\scripts'
$spawnFile = Join-Path $repo 'game\server\terror\itemweaponspawn.cpp'
$idFile = Join-Path $repo 'game\shared\cstrike\cs_weapon_parse.h'
$mapFile = Join-Path $repo 'game\shared\cstrike\weapon_csbase.cpp'
$manifest = Join-Path $gameScripts 'weapon_manifest.txt'
$ammoPack = Join-Path $repo 'game\shared\terror\weapons\item_ammopack.cpp'
$spawn = Get-Content $spawnFile -Raw
$ids = Get-Content $idFile -Raw
$map = Get-Content $mapFile -Raw
$manifestText = Get-Content $manifest -Raw
$ammoPackText = Get-Content $ammoPack -Raw
$items = @(
    @{ name='ammo_pack'; id='WEAPON_AMMO_PACK'; script='weapon_ammo_pack' },
    @{ name='flare'; id='WEAPON_FLARE'; script='weapon_flare' },
    @{ name='flash'; id='WEAPON_FLASH'; script='weapon_flash' },
    @{ name='law_rocket'; id='WEAPON_LAW_ROCKET'; script='weapon_law_rocket' },
    @{ name='machinegun'; id='WEAPON_MACHINEGUN'; script='weapon_machinegun' },
    @{ name='survivorfist'; id='WEAPON_SURVIVORFIST'; script='weapon_survivorfist' },
    @{ name='propanetank'; id='WEAPON_PROPANETANK'; script='weapon_propanetank' },
    @{ name='oxygentank'; id='WEAPON_OXYGENTANK'; script='weapon_oxygentank' },
    @{ name='gnome'; id='WEAPON_GNOME'; script='weapon_gnome' },
    @{ name='cola_bottles'; id='WEAPON_COLA_BOTTLES'; script='weapon_cola_bottles' },
    @{ name='fireworkcrate'; id='WEAPON_FIREWORKCRATE'; script='weapon_fireworkcrate' }
)
foreach ($item in $items) {
    $decl = 'DECLARE_WEAPON_SPAWN(' + $item.name + ', ' + $item.id + ');'
    if (-not $spawn.Contains($decl)) { throw "Missing spawn registration: $decl" }
    $scriptFile = Join-Path $gameScripts ($item.script + '.txt')
    if (-not (Test-Path $scriptFile)) { throw "Missing weapon script: $scriptFile" }
    if (-not $manifestText.Contains('scripts/' + $item.script + '.txt')) { throw "Weapon script absent from manifest: $($item.script)" }
}
foreach ($id in @('WEAPON_FLARE','WEAPON_FLASH','WEAPON_LAW_ROCKET','WEAPON_SURVIVORFIST')) {
    if (-not $ids.Contains($id)) { throw "Missing CSWeaponID: $id" }
}
foreach ($name in @('weapon_flare','weapon_flash','weapon_law_rocket','weapon_survivorfist')) {
    if (-not $map.Contains('"' + $name + '"')) { throw "Missing WeaponNames entry: $name" }
}
foreach ($name in @('weapon_machinegun_spawn','weapon_flare_spawn','weapon_flash_spawn','weapon_law_rocket_spawn','weapon_survivorfist_spawn')) {
    if (-not $map.Contains('"' + $name + '"')) { throw "Missing spawn-name mapping: $name" }
}
if (-not $ammoPackText.Contains('LINK_ENTITY_TO_CLASS( weapon_ammo_pack, CItemAmmoPack );')) { throw 'ammo_pack entity link missing' }
if (-not $ammoPackText.Contains('PRECACHE_WEAPON_REGISTER( weapon_ammo_pack );')) { throw 'ammo_pack precache registration missing' }
if (-not $spawn.Contains('if ( IsUnusedTestWeaponID( weaponID ) )')) { throw 'Test-only items are not excluded from random weapon selection' }
if (-not $spawn.Contains('m_itemCount = 1;')) { throw 'Manual test spawners do not receive a default item count' }
if (-not $manifestText.Contains('//UNUSED')) { throw 'Manifest test-only marker missing' }
Write-Output 'PASS: 11 spawn registrations, scripts and manifest entries'
Write-Output 'PASS: appended weapon IDs, aliases and explicit spawn-name mappings'
Write-Output 'PASS: ammo_pack link/precache and ammo-less spawn safeguards'
Write-Output 'PASS: test-only items excluded from random campaign weapon pool'
Write-Output 'Manual test: ent_create weapon_ammo_pack_spawn; weapon_flare_spawn; weapon_flash_spawn; weapon_law_rocket_spawn; weapon_machinegun_spawn; weapon_survivorfist_spawn; weapon_propanetank_spawn; weapon_oxygentank_spawn; weapon_gnome_spawn; weapon_cola_bottles_spawn; weapon_fireworkcrate_spawn'
