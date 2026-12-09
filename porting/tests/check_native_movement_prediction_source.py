"""Check retail movement evidence and the restored prediction/deploy routes."""
from pathlib import Path
import struct
import re

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path("C:/ReverseEngineering/L4D2")


def source(path):
    return (ROOT / path).read_text(encoding="latin1")


server = (NATIVE / "Server/Binary/server.so").read_bytes()
client = (NATIVE / "Client/Binary/client.so").read_bytes()
for binary in (server, client):
    assert b"m_duckUntilOnGround\0" in binary
    assert b"m_flVelocityModifier\0" in binary

# Local ELF vtables and constants from the compared retail version.
assert struct.unpack_from("<I", server, 0xC1A528 + 34 * 4)[0] == 0x4EC1F0
assert struct.unpack_from("<I", client, 0xB5DF68 + 34 * 4)[0] == 0x4D8A00
assert struct.unpack_from("<f", server, 0xBFA528)[0] == 30.0

# Both retail DoJump implementations contain the same immediate stamina cost.
for binary in (server, client):
    assert struct.pack("<I", 0x44A47943) in binary

server_header = source("game/server/cstrike15/cs_player.h")
server_player = source("game/server/cstrike15/cs_player.cpp")
client_player = source("game/client/cstrike15/c_cs_player.cpp")
assert "CNetworkVar( bool, m_duckUntilOnGround );" in server_header
assert "SendPropBool( SENDINFO( m_duckUntilOnGround ) )" in server_player
assert "RecvPropBool( RECVINFO( m_duckUntilOnGround ) )" in client_player
assert "DEFINE_PRED_FIELD( m_duckUntilOnGround, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE )" in client_player
assert "DEFINE_PRED_FIELD_TOL( m_flVelocityModifier, FIELD_FLOAT, FTYPEDESC_INSENDTABLE" in client_player

movement_source = source("game/shared/terror/terrorgamemovement.cpp")
jump = movement_source.split("void CTerrorGameMovement::PerformTerrorJump(", 1)[1].split("\n}", 1)[0]
assert jump.index("SetGroundEntity( NULL )") < jump.index("DoAnimationEvent( PLAYERANIMEVENT_JUMP )") < jump.index("TryDuckJump()")
assert "mv->m_vecVelocity.z *= 1.0f - m_pCSPlayer->m_flStamina * 0.00019f;" in jump
assert "( launchVelocity || !player->IsBot() )" in jump
assert "GetZombieClass() != ZOMBIE_CLASS_JOCKEY" in jump
assert jump.index("m_pCSPlayer->m_flStamina =") < jump.index("FinishGravity()")
assert "PerformTerrorJump( NULL, 0.0f );" in movement_source
assert "PerformTerrorJump( &vecVelocity, pLunge ? pLunge->GetLungeUp() : pLeap->GetLeapUp() );" in movement_source
client_launch = movement_source.split("bool CTerrorGameMovement::CheckLungeButton()", 2)[2].split("\n}", 1)[0]
assert "GetPredictedLaunch( velocity, up )" in client_launch
assert client_launch.index("m_bAbilityReady = false") < client_launch.index("PerformTerrorJump( &velocity, up )")
terror_client = source("game/client/terror/ClientTerrorPlayer.cpp")
assert "DEFINE_PRED_FIELD( m_bAbilityReady, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE )" in terror_client
assert "GetAbilityOwner() != m_pTerrorPlayer" in client_launch
for ability in ("Lunge.cpp", "Leap.cpp"):
    assert "GetPredictedLaunch" in source("game/shared/terror/Abilities/" + ability)
assert "DEFINE_PRED_FIELD( m_nGhostAttackButtons, FIELD_INTEGER, FTYPEDESC_INSENDTABLE )" in terror_client
assert "m_pTerrorPlayer->m_nGhostAttackButtons &= pMove->m_nButtons" in movement_source
assert "pMove->m_nButtons &= ~blocked" in movement_source
assert "RecordPredictedWallContact( trace->plane.normal )" in movement_source
hunter = source("game/shared/terror/Abilities/Lunge.cpp")
assert hunter.count("HunterWallLungeDirection(") == 1
assert hunter.count("BuildWallLungeVector(") == 3
for field in ("m_flWallLungeUntil", "m_vecContactNormal", "m_bHitPlayer", "m_bLungeDamaged", "m_flLungeStartTime"):
    assert "SENDINFO( " + field + " )" in hunter
    assert "RECVINFO( " + field + " )" in hunter
    assert re.search(r"DEFINE_PRED_FIELD(?:_TOL)?\(\s*" + field + r"\s*,", hunter)
movement = movement_source.split(
    "void CTerrorGameMovement::ApplyMovementFatigue()", 1)[1].split("\n}", 1)[0]
assert movement.index("ability->GetSpeedOverride() >= 0.0f") < movement.index("powf(")
assert "m_bTongueActive" in movement and "m_flChargeImpactEndTime" in movement

gun = source("game/shared/terror/weapons/terrorgun.cpp")
deploy = gun.split("bool CTerrorGun::Deploy()", 1)[1].split("\n}", 1)[0]
assert deploy.index("ReconcileDualWield( true )") < deploy.index("BaseClass::Deploy()")
reconcile = gun.split("void CTerrorGun::ReconcileDualWield( bool deploying )", 1)[1].split("\n}", 1)[0]
assert "if ( !deploying )\n\t\tSendWeaponAnim( ACT_VM_IDLE );" in reconcile
print("PASS: retail vtable/air cap, jump prediction, Hunter/Jockey launch fatigue, ability speed ownership and dual deploy source routes; no runtime validation.")
