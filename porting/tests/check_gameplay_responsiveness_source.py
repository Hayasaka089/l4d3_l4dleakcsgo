"""Source-level regressions for Terror movement and weapon timing."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]


def source(name):
    return (ROOT / name).read_text(encoding="latin1")


def body(name, signature, following):
    return source(name).split(signature, 1)[1].split(following, 1)[0]


movement = body("game/shared/terror/terrorgamemovement.cpp",
                "void CTerrorGameMovement::CheckParameters( void )", "\n}")
assert re.search(r"if\s*\(\s*m_pTerrorPlayer\s*\)\s*mv->m_flClientMaxSpeed\s*=\s*mv->m_flMaxSpeed", movement)

death = body("game/server/terror/TerrorPlayer.cpp",
             "void CTerrorPlayer::DropWeapons( bool bThrow )", "\n}")
assert re.search(r"if\s*\(\s*IsSurvivor\(\)\s*&&\s*pWeapon->GetSlot\(\)\s*==\s*WEAPON_SLOT_PISTOL\s*\)\s*\{\s*RemovePlayerItem\( pWeapon \);\s*UTIL_Remove\( pWeapon \);\s*continue;", death)
assert death.index("UTIL_Remove( pWeapon )") < death.index("Weapon_Drop( pWeapon")

switch = body("game/client/terror/ClientTerrorPlayer.cpp",
              "bool C_ClientTerrorPlayer::Weapon_CanSwitchTo(", "\n}")
assert "IsGettingUp()" in switch

deploy = body("game/shared/terror/weapons/TerrorWeapon.cpp", "bool CTerrorWeapon::Deploy()", "\n}")
assert "m_flNextPrimaryAttack = now + deployDuration;" in deploy
assert "m_flNextSecondaryAttack = now;" in deploy
assert "owner->SetNextAttack( now );" in deploy
gun_deploy = body("game/shared/terror/weapons/terrorgun.cpp", "bool CTerrorGun::Deploy()", "\n}")
assert gun_deploy.index("ReconcileDualWield( true )") < gun_deploy.index("BaseClass::Deploy()")
assert "SetNextAttack(" not in gun_deploy

const = source("public/const.h")
assert re.search(r"#ifdef TERROR\s*#define DEFAULT_TICK_INTERVAL_PC\s*\(1\.0 / 30\.0\).*\n#else\s*#define DEFAULT_TICK_INTERVAL_PC\s*\(1\.0 / 64\.0\)", const)

print("Terror gameplay responsiveness source checks passed")
