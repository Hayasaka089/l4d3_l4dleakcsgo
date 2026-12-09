"""Source wiring and specification scenarios; no compilation or game execution."""
from source_text import SourceText
from pathlib import Path
import json

root = Path(__file__).resolve().parents[2]
def read(name):
    data = (root / name).read_bytes()
    try:
        return SourceText(data.decode('utf-8')).replace('\r\n', '\n')
    except UnicodeDecodeError:
        return SourceText(data.decode('cp1252')).replace('\r\n', '\n')

gun = read('game/shared/terror/weapons/terrorgun.cpp')
player = read('game/server/terror/TerrorPlayer.cpp')
shared = read('game/shared/basecombatcharacter_shared.cpp')
reload = gun.split('bool CTerrorGun::Reload()', 1)[1].split('bool CTerrorGun::IsSingleReload', 1)[0]
finish = gun.split('void CTerrorGun::FinishReload()', 1)[1].split('void CTerrorGun::AbortReload()', 1)[0]
abort = gun.split('void CTerrorGun::AbortReload()', 1)[1].split('bool CTerrorGun::Reload()', 1)[0]
assert 'GetSpareMagazineCount() <= 0' in reload
assert 'm_nUpgradedPrimaryAmmoLoaded = 0' in reload
assert 'm_bInReload && m_iClip1 == 0' in finish
assert 'pOwner->SetAmmoCount( reserve - GetMaxClip1(), m_iPrimaryAmmoType )' in finish
assert 'SetAmmoCount' not in abort and 'RemoveAmmo' not in abort
assert '!IsSingleReload()' in gun and 'GetTerrorWeaponData().m_bUsesMagazineReserve' in gun
assert 'magazineMode ? 0 : MAX( 0, reserve )' in player
assert 'int CTerrorPlayer::GiveAmmo' in player
assert 'finiteMagazines' in shared and shared.count('ConVarRef magazineSystem') == 2
assert 'GetSpareMagazineCount()' in read('game/client/terror/hud/terrorweaponselection.cpp')
assert 'game/advanced/magazine_ammo' in read('matchmaking/terror/mm_framework.cpp')
assert read('game/client/terror/gameui/mod/gameui_stubs.cpp').count('game/advanced/magazine_ammo') == 3

# Independent expected transitions: reload start discards the old clip, finish
# replaces it with one full spare. No-spare reload attempts leave the clip intact.
scenarios = [
    (30, 29, 3, True, (30, 2, 29)),
    (30, 0, 3, True, (30, 2, 0)),
    (30, 1, 1, True, (30, 0, 1)),
    (30, 7, 0, True, (7, 0, 0)),
    (30, 30, 3, True, (30, 3, 0)),
    (30, 14, 3, False, (0, 3, 14)),
    (30, 0, 3, False, (0, 3, 0)),
    (15, 2, 3, True, (15, 2, 2)),
    (30, 12, 3, True, (30, 2, 12)),  # dual pistols
    (1, 0, 3, True, (1, 2, 0)),      # grenade launcher
    (50, 49, 30, True, (50, 29, 49)),
]
for capacity, clip, spares, complete, expected in scenarios:
    admitted = clip < capacity and spares > 0
    discarded = clip if admitted else 0
    actual = (capacity if complete else 0, spares - int(complete), discarded) if admitted else (clip, spares, 0)
    assert actual == expected
    after_clip, after_spares, lost = actual
    # An interrupted reload keeps all spares; completion removes exactly one.
    assert after_clip + capacity * after_spares + lost == clip + capacity * spares

report = {'specification_scenarios': len(scenarios), 'source_wiring': 'passed',
          'compiled': False, 'in_game_tested': False}
(root / 'porting/magazine_ammo_validation.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report))
