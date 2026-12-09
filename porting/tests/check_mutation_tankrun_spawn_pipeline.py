"""Check the shipped Tank Run script against the executable C++ spawn path."""
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "porting/tools"))
sys.path.insert(0, str(ROOT / "porting/tests"))
from audit_l4d2_script_corpus import LAYERS, read_pack
from audit_nuc_director import decode

steam = Path("C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2")
script_keys = {
    "scripts/vscripts/tankrun.nuc",
    "scripts/vscripts/scriptedmode.nuc",
    "scripts/vscripts/mutation1.nuc",
    "scripts/vscripts/mutation15.nuc",
}
mounted = {}
for layer in LAYERS:
    mounted.update(read_pack(steam / layer / "pak01_dir.vpk",
                             lambda key: key in script_keys))
scripts = {name: decode(mounted[name]).decode("utf-8") for name in script_keys}
tankrun = scripts["scripts/vscripts/tankrun.nuc"]
bootstrap = scripts["scripts/vscripts/scriptedmode.nuc"]

# Tank Run is a script-managed boss-wave mode. Its ordinary boss/director
# exclusions must stay intact. The Tank is created only after the safe-area
# event and the game's recurring worldspawn I/O.
for required in (
    "cm_TankRun = true", "cm_ProhibitBosses = true", "cm_TankLimit = 8",
    "cm_MaxSpecials = 0", "NoMobSpawns = true",
    "function OnGameEvent_round_start_post_nav",
    "function OnGameEvent_player_left_safe_area",
    "function SpawnTankThink()", "ZSpawn( { type = 8 } )",
    'EntFire( "worldspawn", "RunScriptCode", "g_ModeScript.TankRunThink()"',
):
    assert required in tankrun, required
assert "ClearGameEventCallbacks()" in bootstrap
assert 'IncludeScript( modename, g_ModeScript )' in bootstrap
assert 'MergeSessionOptionTables()' in bootstrap

challenge = (ROOT / "game/server/terror/Director/DirectorChallengeMode.cpp").read_text()
manager = (ROOT / "game/server/terror/ZombieManager.cpp").read_text()
script_vm = (ROOT / "game/server/vscript_server.cpp").read_text()
nav = (ROOT / "game/server/terror/terror_nav_mesh.cpp").read_text()
director = (ROOT / "game/server/terror/Director.cpp").read_text()
queue = (ROOT / "game/server/cbase.cpp").read_text()

init = challenge.split("bool CDirectorChallengeMode::InitScriptsNonVirtual()", 1)[1].split(
    "bool CDirectorChallengeMode::IsOptionalModeScript", 1)[0]
assert init.index("m_nSpawnSetRule = SCRIPTED_SPAWN_SURVIVORS;") < init.index(
    'RunScript( "scriptedmode"')
# Stage-managed spawns must continue to select their authored source.
stage = challenge.split("bool CDirectorChallengeMode::GetNextStage(", 1)[1].split(
    "void CDirectorChallengeMode::RememberModeConvar", 1)[0]
assert 'm_nSpawnSetRule = TheDirector->GetScriptValue( "SpawnSetRule", 0 )' in stage
selector = manager.split("void ZombieManager::BuildSpecialSpawnAreas(", 1)[1].split(
    "bool ZombieManager::GetRandomPZSpawnPosition(", 1)[0]
assert "case SCRIPTED_SPAWN_SURVIVORS:" in selector
assert "AccumulateSurvivorActiveSet( &active )" in selector
assert "case SCRIPTED_SPAWN_FINALE:" in selector
assert "m_finaleSpawnAreas" in selector
assert 'TheZombieManager->OnTankSpawned();' not in manager  # Director owns this callback
assert "TheDirector->OnTankSpawned();" in manager
zspawn = manager.split("bool ZombieManager::ScriptSpawnZombie(", 1)[1].split(
    "CTerrorPlayer *ZombieManager::SpawnSpecial", 1)[0]
assert 'GetValue( table, "type", &value )' in zspawn
assert "GetRandomPZSpawnPosition( static_cast<ZombieClassType>( type ), 5" in zspawn
assert "CTerrorPlayer *tank = SpawnTank( position, angles, true )" in zspawn
assert 'ScriptRegisterFunctionNamed( g_pScriptVM, TerrorZSpawn, "ZSpawn"' in script_vm
assert 'ScriptRegisterFunctionNamed( g_pScriptVM, TerrorGetInfectedStats, "GetInfectedStats"' in script_vm
assert '"__CollectGameEventCallbacks"' in script_vm
assert 'CreateEvent( "round_start_post_nav" )' in nav
assert 'CreateEvent( "player_left_safe_area" )' in director
assert 'gEntList.FindEntityByClassname( target, STRING(pe->m_iTarget) )' in queue

# The existing production-extraction fixture compiles/executes the native
# spawn-source switch. It guards the TankRun fix against regression in that
# shared selector and the scripted finale/positional modes.
subprocess.run([sys.executable, str(ROOT / "porting/tests/check_native_special_spawn_collections.py")],
               cwd=ROOT, check=True)
print("PASS: retail Tank Run event loop, active-set default, staged spawn sets, ZSpawn and real selector")
