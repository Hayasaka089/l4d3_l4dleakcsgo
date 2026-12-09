"""Inspect maker output ownership and failure policy against retail instructions."""
from pathlib import Path
import json

root = Path(__file__).resolve().parents[2]
source = (root / 'game/server/env_entity_maker.cpp').read_bytes().decode('latin1')
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
records = json.loads((root / 'porting/logs/l4d2_native_output_records.json').read_text())['outputs']
assert {r['name'] for r in records if r['datamap_owners']==['CEnvEntityMaker']} == {'OnEntitySpawned','OnEntityFailedSpawn'}
spawn = source.split('void CEnvEntityMaker::SpawnEntity( Vector',1)[1].split('void CEnvEntityMaker::SpawnEntityFromScript',1)[0]
force = source.split('void CEnvEntityMaker::InputForceSpawn( inputdata_t',1)[1].split('void CEnvEntityMaker::InputForceSpawnAtEntityOrigin',1)[0]
assert spawn.index('CreateInstance(') < spawn.index('hNewEntities.Count() == 0') < spawn.index('m_pOutputOnSpawned.FireOutput( this, this )')
assert spawn.index('m_hCurrentInstance = hNewEntities[0]') < spawn.index('m_pOutputOnSpawned.FireOutput')
assert spawn.index('m_pOutputOnSpawned.FireOutput') < spawn.index('if ( m_flPostSpawnSpeed )') < spawn.index('CreationComplete(')
assert 'm_pOutputOnFailedSpawn' not in spawn
assert force.count('m_pOutputOnFailedSpawn.FireOutput( this, this )') == 2
assert force.index('FindTemplate()') < force.index('SF_ENTMAKER_CHECK_FOR_SPACE') < force.index('SF_ENTMAKER_CHECK_PLAYER_LOOKING') < force.index('SpawnEntity();')
# Native failure event carries maker as activator/caller, zero delay.
assert b[0x6819ac:0x6819b4] == bytes.fromhex('895c2408895c2404')
assert b[0x6819bd:0x6819c5] == bytes.fromhex('c744240c00000000')
assert b[0x6819c5:0x6819ca] == bytes.fromhex('e846c5faff')
# Native success carries the same context, before autoscheduling/momentum.
assert b[0x680ea0:0x680ea8] == bytes.fromhex('895c2408895c2404')
assert b[0x680eab:0x680eb0] == bytes.fromhex('e860d0faff')
print('PASS: entity maker output set, context, failure gates and success ordering. No build or runtime validation.')
