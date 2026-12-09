"""Read-only retail group-table and revisit ownership/data-path checks.

Does not compile, execute C++, launch the game or claim runtime parity.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
BINARY = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()


def read(name):
    return (ROOT / name).read_bytes().decode('utf-8').replace('\r\n', '\n')


def native_string(address):
    return BINARY[address:BINARY.index(0, address)].decode('ascii')


items = read('game/server/terror/Director/DirectorItemManager.cpp')
director = read('game/server/terror/Director.cpp')
spawn = read('game/shared/terror/weapons/l4d_weapon_spawn.cpp')

# Both original classname and physical-model tables must be covered. These are
# independent initialized ELF data, not a second copy of the port's constants.
classes = re.search(r's_revisitSpawnClasses\[\]\s*=\s*\{(.*?)\};', items, re.S)[1]
classes = re.findall(r'"([^"]+)"', classes)
expected = [native_string(a) for a in range(0xcd4c60, 0xcd54e0, 128)]
expected += [native_string(0xcd461f), native_string(0xc01117)]
assert classes == expected
models = re.search(r's_revisitPropModels\[\]\s*=\s*\{(.*?)\};', items, re.S)[1]
assert re.findall(r'"([^"]+)"', models) == [native_string(a) for a in range(0xcd4a60, 0xcd4c60, 128)]

reset = items.split('void CDirectorItemManager::Reset(', 1)[1].split('\n}', 1)[0]
assert 'm_revisitHistory' not in reset
change = items.split('void CDirectorItemManager::OnBeginChangeLevel(', 1)[1].split('\n}', 1)[0]
assert change.index('SaveRevisitItems();') < change.index('Reset();')
save = items.split('void CDirectorItemManager::SaveRevisitItems()', 1)[1].split('bool CDirectorItemManager::RestoreRevisitItems()', 1)[0]
assert 'if ( !revisitable ) return;' in save
assert 'new KeyValues( map )' in save
assert 'm_revisitHistory.AddToTail( snapshot )' in save
assert 'if ( snapshot->GetFirst' not in save  # preserve empty captures too
for value in ('GetAbsOrigin()', 'GetAbsAngles()', 'GetRemainingCount()',
              'GetSelectedWeapon()', 'GetSpawnedWeaponName_Subtype()', 'GetSpawnFlags()'):
    assert value in save, value
assert 'STRING( entity->GetModelName() )' in save

restore = items.split('bool CDirectorItemManager::RestoreRevisitItems()', 1)[1]
assert restore.index('if ( !snapshot ) return false;') < restore.index('UTIL_Remove( remove[i] )')
assert restore.index('UTIL_Remove( remove[i] )') < restore.index('CreateEntityByName')
for value in ('SetAbsOrigin( origin )', 'SetAbsAngles( angles )', 'SetModelName(',
              'SetRevisitState(', 'KeyValue( "melee_weapon"', 'AddSpawnFlags('):
    assert restore.index(value) < restore.index('DispatchSpawn( entity )'), value
assert 'snapshot->deleteThis()' not in restore  # retry must reuse the same capture
assert 'SetRevisitState( const char *weapon, int count )' in spawn
assert 'm_count = count;' in spawn and 'm_remaining = count;' in spawn
assert 'm_iszSelectedWeapon = AllocPooledString( weapon )' in spawn
assert '!HasSpawnFlags( 2 | 32768 )' in spawn
assert BINARY[0x897df0:0x897df3] == bytes.fromhex('80ce80')  # native flag 32768

new_level = director.split('void CDirector::OnLevelInit(', 1)[1].split('void CDirector::OnLevelShutdown', 1)[0]
assert 'if ( !continuingScenario )' in new_level
assert new_level.index('if ( !continuingScenario )') < new_level.index('ClearRevisitHistory()')
for entry, following in [('OnServerActivate', 'OnBeginChangeLevel'), ('OnRoundStart', 'BeginRoundRestart')]:
    part = director.split('void CDirector::' + entry, 1)[1].split('void CDirector::' + following, 1)[0]
    assert 'RestoreRevisitItems();' in part
assert 'GetMapInfoByBspName' in items and 'chapter->GetBool( "revisitable" )' in items
assert 'chapter->GetString( "revisit_source" )' in items
assert 'c4m' not in items  # mechanism applies to community campaigns too

print('Passed original 19-class/four-model tables, remaining quantities/subtypes/transforms, empty captures, direct-load fallback, replay-on-retry lifetime and native density-bypass flag. Runtime, checkpoint inventory transfer and Versus initial-layout snapshots remain unverified.')
