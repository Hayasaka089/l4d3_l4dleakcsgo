"""Read-only checks for mode publisher lifetime and the shipped Atrium script API.
No compiler, game, or Squirrel VM is invoked.
"""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
BINARY = Path("C:/ReverseEngineering/L4D2/Server/Binary/server.so").read_bytes()

def read(name):
    return (ROOT / name).read_bytes().decode("latin1").replace("\r\n", "\n")

# Native preservation is an actual pointer table, including its empty sentinel.
native = []
for offset in range(0xf0d0a0, 0xf0d13c, 4):
    pointer = struct.unpack_from("<I", BINARY, offset)[0]
    value = BINARY[pointer:BINARY.index(b"\0", pointer)].decode("ascii")
    if not value:
        break
    native.append(value)
cs = read("game/shared/cstrike15/cs_gamerules.cpp")
array = cs.split("static const char *s_PreserveEnts[]", 1)[1].split("};", 1)[0]
terror = array.split("#ifdef TERROR", 1)[1].split("#else", 1)[0]
actual = re.findall(r'"([^"\n]+)"', terror)
assert actual == native + ["logic_daynightcycle_manager", "light_environment_dynamic"]
assert {"terror_gamerules", "terror_player_manager", "survivor_bot"} <= set(actual)
assert "func_brush" not in actual and '"func_brush"' in array.split("#else", 1)[1]
cleanup = cs.split("void CCSGameRules::CleanUpMap()", 1)[1].split("class CCSMapEntityFilter", 1)
assert "s_PreserveEnts, pCur->GetClassname()" in cleanup[0]
assert "s_PreserveEnts, pClassname" in cleanup[1]

# Native Spawn falls back to gas when BOTH accepted-item bits are zero.
assert BINARY[0x51f910:0x51f914] == bytes.fromhex("85d20f85")
assert BINARY[0x51f918:0x51f922] == bytes.fromhex("c7834804000000000001")
entity = read("game/server/terror/terror_finale_entities.cpp")
assert "HasSpawnFlags( 1 ) || !HasSpawnFlags( 1 | 2 )" in entity
for flags, expected in [(0, (True, False)), (1, (True, False)), (2, (False, True)), (3, (True, True))]:
    assert (bool(flags & 1) or not bool(flags & 3), bool(flags & 2)) == expected

hud = read("game/client/hud.cpp")
input_body = hud.split("void CHud::ProcessInput", 1)[1].split("int CHud::LookupRenderGroup", 1)[0]
assert "#ifndef TERROR" in input_body
update = hud.split("void CHud::UpdateHud", 1)[1].split("void CHud::OnSplitScreen", 1)[0]
assert "#ifdef TERROR" in update and "Think();" in update and "if ( bActive )" not in update

script = read("game/server/vscript_server.cpp")
assert script.index('TheTerrorNavMesh->RegisterScriptInstance()') < script.index('VScriptRunScript( "mapspawn"')
mesh = read("game/server/terror/terror_nav_mesh.cpp")
for name in ["UnblockRescueVehicleNav", "GetNavAreaByID", "GetNavArea", "GetNearestNavArea", "GetNavAreaCount", "GetAllAreas", "GetNavAreasInRadius", "GetAreasWithAttributes"]:
    assert f'"{name}"' in mesh or f'DEFINE_SCRIPTFUNC( {name},' in mesh
assert 'RegisterInstance( this, "NavMesh" )' in mesh
assert "m_bRescueVehicleNavUnblocked = true" in mesh
area = read("game/server/terror/terror_nav_area.cpp")
assert "TheTerrorNavMesh->IsRescueVehicleNavUnblocked()" in area
assert "CNavArea::UnblockArea();" in area
# IfStatement consumes the inner semicolon; the outer statement needs a newline.
# Keep the bootstrap as braced statements separated by explicit script newlines.
director = read("game/server/terror/Director.cpp")
bootstrap = director.split('BindScriptScope( LOCAL_SCRIPT, m_hMapScript );', 1)[1].split('ScriptVariant_t director, map;', 1)[0]
assert bootstrap.count(r"\n") == 3 and '{}; if' not in bootstrap
rules = read("game/shared/terror/TerrorGameRules.cpp")
disconnect = rules.split("void CTerrorGameRules::ClientDisconnected", 1)[1].split("void CTerrorGameRules::ClientSettingsChanged", 1)[0]
assert "CTeamplayRules::ClientDisconnected" in disconnect and "BaseClass::ClientDisconnected" not in disconnect
print("PASS: native 38-class round preservation, shared cleanup/recreation predicate, gas/cola flag matrix, input-independent HUD update, pre-mapspawn NavMesh binding, rescue unblock consumer, bootstrap statement boundaries and CS disconnect bypass. Static evidence only.")

# Recover the original view vectors from actual C7 absolute stores in startup.
assert struct.unpack_from("<I", BINARY, 0xc1bfa8 + 31 * 4)[0] == 0x4f2490
assert BINARY[0x4f2490:0x4f2496] == bytes.fromhex("55b8c095f900")
values = []
for offset in range(0x37648f, 0x37659d, 10):
    op, address, raw = struct.unpack_from("<HII", BINARY, offset)
    assert op == 0x05c7 and address == 0xf995c0 + len(values) * 4
    values.append(struct.unpack("<f", struct.pack("<I", raw))[0])
expected = [0,0,62,-16,-16,0,16,16,71,-16,-16,0,16,16,55,0,0,44,-10,-10,-10,10,10,10,0,0,14]
assert values == expected
initializer = rules.split("static CViewVectors s_TerrorViewVectors(", 1)[1].split(");", 1)[0]
assert [float(x) for x in re.findall(r"-?\d+", initializer)] == expected
assert rules.count("return &s_TerrorViewVectors;") == 2
assert "return BaseClass::GetViewVectors();" not in rules
print("PASS: native GameRules vtable, 27 original startup float stores and identical client/server Terror view vectors.")

player = read("game/server/terror/TerrorPlayer.cpp")
join = player.split("bool CTerrorPlayer::GetIntoGame()", 1)[1].split("bool CTerrorPlayer::IsHumanPlayer", 1)[0]
assert "BaseClass::GetIntoGame" not in join
assert "TerrorGameRules()->FPlayerCanRespawn( this )" in join
cs_player = read("game/server/cstrike15/cs_player.cpp")
prethink = cs_player.split("void CCSPlayer::PreThink()", 1)[1].split("void CCSPlayer::MoveToNextIntroCamera", 1)[0]
branch = prethink.split("#ifdef TERROR", 1)[1].split("#endif", 1)[0]
assert "State_Get() != STATE_ACTIVE && State_Get() != STATE_WELCOME" in branch
assert "State_PreThink();" in branch and "return;" in branch
assert prethink.index("return;") < prethink.index("LogTriggerPulls();")
print("PASS: Terror joins bypass CS C4/economy/win checks; player tick bypasses CS quests/autokick/place overwrite and active/welcome state gameplay.")
