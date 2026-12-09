"""Native mode map I/O lifecycle versus source. Does not build or launch."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
def function(name):
    a=native.index('//===== FUN_'+name)
    b=native.find('//===== ',a+15)
    return native[a:b]
for name, command in [('00505c80','PostSpawnActivate'),('00505d00','PreRoundActivate')]:
    f=function(name)
    assert '"info_gamemode"' in f and f'"{command}",0,0' in f
activate=function('008d5270')
assert '"-navforceanalyze"' in activate and '"-navanalyze"' in activate
assert 'param_1 + 0x518,0,param_1,0' in activate
assert 'param_1 + 0x500,param_1,param_1,0' in function('008d52f0')
post=function('008d53b0');pre=function('008d5320')
for f in [post,pre]:
    assert f.index('FUN_005065c0') < f.index('FUN_00506480') < f.index('FUN_00506c40') < f.index('FUN_00506670')
    assert 'FUN_0063df10(iVar2,0,param_1,0)' in f
assert post.index('FUN_0063df10') < post.index('FUN_0063cb50') < post.index('FUN_0067bd80')
entity=(ROOT/'game/server/terror/terror_finale_entities.cpp').read_text(encoding='utf-8')
rules=(ROOT/'game/shared/terror/TerrorGameRules.cpp').read_text(encoding='utf-8')
mode=entity[entity.index('class CInfoGameMode'):entity.index('class COuttroStats')]
for command in ['PostSpawnActivate','PreRoundActivate','FireScavengeMatchStart']:
    assert f'DEFINE_INPUTFUNC( FIELD_VOID, "{command}"' in mode
assert 'SetNextThink' not in mode and 'IsFirstScavengeMapLoad' not in mode
assert 'm_analyze.FireOutput( NULL, this )' in mode
assert 'm_matchStart.FireOutput( this, this )' in mode
assert mode.count('output->FireOutput( NULL, this )')==2
assert mode.index('g_EventQueue.ServiceEvents()') < mode.index('gEntList.CleanupDeleteList()')
assert 'return NULL; // Unknown modes' in mode
restart=rules[rules.index('void CTerrorGameRules::RestartRound()'):rules.index('void CTerrorGameRules::RunVersusTieBreaker')]
assert restart.index('"round_start_pre_entity"') < restart.index('CleanUpMap()') < restart.index('ActivateMapGameMode( "PostSpawnActivate" )') < restart.index('pPlayer->RoundRespawn()')
assert restart.index('"round_start"') < restart.index('ActivateMapGameMode( "PreRoundActivate" )')
helper=rules[rules.index('static void ActivateMapGameMode'):rules.index('void CTerrorGameRules::LevelInitPreEntity')]
assert 'CUtlVector<EHANDLE>' in helper and 'AcceptInput( inputName, NULL, NULL, empty, 0 )' in helper
spawn=rules[rules.index('CBaseEntity *CTerrorGameRules::GetPlayerSpawnSpot'):rules.index('bool CTerrorGameRules::PlayersAllowedToAttack')]
assert spawn.index('"info_player_coop"') < spawn.index('"info_player_start"')
assert 'LINK_ENTITY_TO_CLASS( info_player_coop, CPointEntity )' in entity
scavenge=(ROOT/'game/server/terror/Director/DirectorScavengeMode.cpp').read_text(encoding='utf-8')
match = function('008b2e50')
assert 'DAT_01000f08 + 0x284) != 0x12' in match and 'iVar2 == 1' in match
assert 'iVar2,"info_gamemode"' in match and 'iVar2,"FireScavengeMatchStart",0,0,0,0' in match
loaded = scavenge.split('void CDirectorScavengeMode::OnMapLoadedNonVirtual()', 1)[1].split('\n}', 1)[0]
assert 'GetRoundNumber() != 0' in loaded and 'IsInSecondHalfOfRound()' in loaded
assert 'm_bSuppressMatchStartOutput' in loaded
assert 'm_bSuppressMatchStartOutput = TerrorGameRules()->GetScenarioRestartReason() == RESTART_MISSION_ABORTED' in scavenge
assert 'g_EventQueue.AddEvent( router, "FireScavengeMatchStart", 0.0f, NULL, NULL )' in loaded
assert restart.index('TheDirector->RestartRound();') < restart.index('m_iScenarioRestartReason = -1;')

# Test the mounted catalog and bootstraps without redirecting the production
# filesystem or executing a script.
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_script_corpus import LAYERS, is_vscript, read_pack

steam = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2')
mounted = {}
for layer in LAYERS:
    mounted.update(read_pack(steam / layer / 'pak01_dir.vpk',
                             lambda key: key == 'scripts/gamemodes.txt' or is_vscript(key)))

catalog = mounted['scripts/gamemodes.txt'].decode('utf-8')
for mode_name, base, slots, scripted in (
    ('coop', 'coop', 4, False),
    ('realism', 'realism', 4, False),
    ('versus', 'versus', 8, False),
    ('survival', 'survival', 4, False),
    ('scavenge', 'scavenge', 8, False),
    ('mutation12', 'versus', 8, True),
    ('mutation15', 'survival', 8, True),
):
    mode_header = re.search(rf'(?m)^\t"{mode_name}"\s*\{{(.*?)^\t\}}', catalog, re.S)
    assert mode_header, mode_name
    assert re.search(rf'"base"\s*"{base}"', mode_header[1]), mode_name
    assert re.search(rf'"maxplayers"\s*"{slots}"', mode_header[1]), mode_name
    has_script = any(f'scripts/vscripts/{mode_name}.{ext}' in mounted for ext in ('nut', 'nuc'))
    assert has_script == scripted, mode_name

from audit_nuc_director import decode

script = decode(mounted['scripts/vscripts/scriptedmode.nuc']).decode('utf-8')
bootstrap = script.split('function ScriptMode_Init(', 1)[1].split('function ', 1)[0]
assert bootstrap.index('IncludeScript( modename, g_ModeScript )') < bootstrap.index(
    'IncludeScript( mapname + "_" + modename, g_MapScript )')
windows = Path('C:/ReverseEngineering/L4D2/Steam_Win32_20261127/export/server.dll.txt')
if windows.is_file():
    win = windows.read_text(encoding='utf-8')
    win_init = win.split('----- FUN_102799c0 @', 1)[1].split('----- ', 1)[0]
    assert win_init.index('"scriptedmode"') < win_init.index('"ScriptMode_Init"')
    win_nav = win.split('----- FUN_102f4fe0 @', 1)[1].split('----- ', 1)[0]
    assert '"TerrorNavMesh::OnRoundRestart"' in win_nav
    assert '"round_start_post_nav"' in win_nav
assert function('008a0140').index('"scriptedmode"') < function('008a0140').index('"ScriptMode_Init"')
assert '"round_start_post_nav"' in function('00985780')
survival_versus = decode(mounted['scripts/vscripts/mutation15.nuc']).decode('utf-8')
assert 'function OnGameEvent_round_start_post_nav(' in survival_versus
nav = (ROOT/'game/server/terror/terror_nav_mesh.cpp').read_text(encoding='utf-8')
nav_restart = nav.split('void TerrorNavMesh::OnRoundRestart(', 1)[1].split('\n}', 1)[0]
assert nav_restart.index('ComputeFlowDistances();') < nav_restart.index('FindBreakables();')
assert nav_restart.index('FindBreakables();') < nav_restart.index('"round_start_post_nav"')
assert nav_restart.index('"round_start_post_nav"') < nav_restart.index('FireEvent( event )')

challenge = (ROOT/'game/server/terror/Director/DirectorChallengeMode.cpp').read_text(encoding='utf-8')
vscript = (ROOT/'game/server/vscript_server.cpp').read_bytes().decode('latin1')
metadata = (ROOT/'public/matchmaking/terror/terror_mode_metadata.h').read_text(encoding='utf-8')
assert '"realismversus"' in metadata and 'return "mutation12"' in metadata
assert '"versussurvival"' in metadata and 'return "mutation15"' in metadata
assert 'm_OptionalModeScript = !hasRequestedScript && IsTerrorNativeMode( mode ) ? mode : "";' in challenge
include = vscript.split('bool DoIncludeScript(', 1)[1].split('int GetDeveloperLevel()', 1)[0]
assert include.index('if ( missingOrEmpty )') < include.index('IsOptionalModeScript( pszScript )')
# The path guard intentionally raises for malformed paths before loading.
# The optional native-mode exception applies only to missing/empty scripts.
assert include.index('VScriptIsRelativeIncludePath( pszScript )') < include.index('VScriptRunScript(')
optional = include.index('IsOptionalModeScript( pszScript )')
assert optional < include.index('return false;', optional) < include.index('RaiseException(', optional)
assert 'RunScript( "scriptedmode", CDirector::MAP_SCRIPT, true )' in challenge
assert 'TheDirector->GetChallengeMode()->UpdateModeConvars();' in rules
assert 's_terrorRealismConVars' not in rules
assert 'LoadTerrorModeCatalog( filesystem, stock )' in challenge
assert 'for ( int i = chain.Count() - 1; i >= 0; --i )' in challenge

print('Passed original/source game-mode inputs, output contexts, mode selection, immediate I/O/deletion, restart ordering, Scavenge match input dispatch and registered coop spawn fallback. No compiler/game invoked.')
