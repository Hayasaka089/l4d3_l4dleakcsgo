"""Native port source contracts and independent gameplay-specification cases.

This does not execute the game or substitute for live prediction tests.
"""
from pathlib import Path

root = Path(__file__).resolve().parents[2]


def read(path):
    return (root / path).read_bytes().decode("latin-1").replace("\r\n", "\n")


gun = read("game/shared/terror/weapons/terrorgun.cpp")
player = read("game/server/terror/terrorplayer.cpp")
common = read("game/shared/basecombatcharacter_shared.cpp")
spawn = read("game/server/terror/itemweaponspawn.cpp")
hud = read("game/client/terror/hud/terrorweaponselection.cpp")
reload = gun.split("bool CTerrorGun::Reload( void )", 1)[1].split("void CTerrorGun::FinishReload", 1)[0]
finish = gun.split("void CTerrorGun::FinishReload( void )", 1)[1].split("void CTerrorGun::AbortReload", 1)[0]
abort = gun.split("void CTerrorGun::AbortReload( void )", 1)[1].split("void PlayReloadSoundEffects", 1)[0]
assert '"ammo_magazine_system", "0"' in gun
assert "GetSpareMagazineCount() <= 0" in reload
assert reload.index("if ( ret )") < reload.index("SetUpgradedPrimaryAmmoCount( 0 )")
assert "m_bInReload && m_iClip1 == 0" in finish
assert "owner->GetAmmoCount( m_iPrimaryAmmoType ) - GetMaxClip1()" in finish
assert "SetAmmoCount" not in abort and "RemoveAmmo" not in abort
assert common.count('ConVarRef magazineSystem( "ammo_magazine_system", true )') >= 2
assert "finiteGun->SetExtraAmmoCount( 0 )" in player
assert "gun->SetExtraAmmoCount( 0 )" in player
assert "gun->EquipSecondWeapon( capacity )" in spawn
assert hud.count("GetSpareMagazineCount()") >= 2
assert "1023 / capacity" in gun

# Independent specification, expressed in rounds so reserve tails are visible.
cases = [
    (30, 29, 90, True, (30, 60, 29)),
    (30, 0, 90, True, (30, 60, 0)),
    (30, 1, 30, True, (30, 0, 1)),
    (30, 7, 0, True, (7, 0, 0)),
    (30, 7, 29, True, (7, 29, 0)),
    (30, 30, 90, True, (30, 90, 0)),
    (30, 14, 90, False, (0, 90, 14)),
    (30, 0, 90, False, (0, 90, 0)),
    (30, 12, 45, True, (30, 15, 12)),
]
for capacity, clip, reserve, completed, expected in cases:
    admitted = clip < capacity and reserve >= capacity
    if admitted:
        actual = (capacity if completed else 0, reserve - capacity * completed, clip)
    else:
        actual = (clip, reserve, 0)
    assert actual == expected
    assert sum(actual) == clip + reserve

for capacity in (1, 8, 15, 30, 50, 150):
    for count in (0, 3, 30):
        reserve = min(count, 1023 // capacity) * capacity
        assert 0 <= reserve <= 1023 and reserve % capacity == 0

print("PASS: native source contracts, 9 reload specification cases, 18 reserve bounds; no runtime execution")
