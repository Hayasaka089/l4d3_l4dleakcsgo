"""Native zombie-spawner records/callbacks and source dispatch; no compiler."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/terror/Director/info_zombie_spawn.cpp').read_text()

def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target

for i, name in enumerate(('Normal', 'Smoker', 'Boomer', 'Hunter', 'Spitter',
                          'Jockey', 'Charger', 'Witch', 'Tank')):
    typ, member, offset, flags, external = struct.unpack_from('<5I', b, 0xf501e0 + i * 64)
    assert typ == 11 and flags >> 16 & 0x10 and offset == 0x44c + i * 24
    assert b[external:b.index(b'\0', external)].decode() == 'OnSpawn' + name
    assert f'DEFINE_OUTPUT( m_OutputOnSpawn{name}, "OnSpawn{name}" )' in s
# Native selected-output dispatch: caller=this, event array indexed by actual
# spawned combat class, input activator, delay0. Store last handle afterwards.
assert b[0x8c4f5e:0x8c4f62] == bytes.fromhex('897c2408')
assert b[0x8c4f6d:0x8c4f76] == bytes.fromhex('8d84c74c0400008b11')
assert b[0x8c4f79:0x8c4f7d] == bytes.fromhex('89542404')
call(0x8c4f7d, 0x62df10)
# A real failed creation jumps to handle=NULL; population-data errors return
# earlier without reaching this block. Successful non-combat/out-of-range
# entities keep their handle but do not emit the Normal output.
assert b[0x8c4e50:0x8c4e54] == bytes.fromhex('85db0f84')
assert 0x8c4e58 + struct.unpack_from('<i', b, 0x8c4e54)[0] == 0x8c4d8b
assert b[0x8c4d8b:0x8c4d95] == bytes.fromhex('c78748040000ffffffff')
assert b[0x8c4e63:0x8c4e67] == bytes.fromhex('85c07414')
assert b[0x8c4e72:0x8c4e77] == bytes.fromhex('83f8080f86')
assert 0x8c4e7b + struct.unpack_from('<i', b, 0x8c4e77)[0] == 0x8c4f58
spawn = s.split('void CInfoZombieSpawn::InputSpawnZombie', 1)[1].split('void CInfoZombieSpawn::InputStartleZombie', 1)[0]
assert spawn.index('if ( !spawned )') < spawn.index('output->FireOutput( inputData.pActivator, this )') < spawn.index('m_hSpawnedZombie = spawned')
assert 'if ( spawnAttempted ) m_hSpawnedZombie = NULL;' in spawn
assert '&spawnAttempted' in spawn and 'bool spawnAttempted = false;' in spawn
assert 'int type = -1;' in spawn and 'dynamic_cast<Infected *>( spawned )' in spawn
assert 'COutputEvent *output = NULL;' in spawn and 'if ( output )' in spawn
assert 'case ZOMBIE_CLASS_COMMON:' in spawn
manager = (ROOT / 'game/server/terror/ZombieManager.cpp').read_bytes().decode('latin1')
population = manager.split('CBaseEntity *ZombieManager::SpawnPopulationZombie(', 1)[1].split('CBaseEntity *ZombieManager::SpawnNamedZombie(', 1)[0]
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
start = native.index('//===== FUN_008d4ba0 @')
native = native[start:native.index('//=====', start + 10)]
assert 'RandomInt(1,100)' in native and 'iVar6 = iVar6 + iVar3' in native
assert 'if (iVar2 <= iVar6)' in native
assert population.index('*spawnAttempted = false') < population.index('FindKey(')
assert population.index('return NULL;') < population.index('*spawnAttempted = true') < population.index('return SpawnNamedZombie(')
assert 'RandomInt( 1, 100 )' in population and 'cumulative += entry->GetInt()' in population
assert 'if ( roll > cumulative ) continue;' in population
assert 'SelectPopulationModel(' not in population and '? population : ""' in population
load = manager.split('void ZombieManager::LoadPopulationData()', 1)[1].split('KeyValues *ZombieManager::FindPopulation', 1)[0]
assert 'entry->SetInt' not in load  # missing assets must not change probability

typ, member, offset, flags, external = struct.unpack_from('<5I', b, 0xf04780)
assert typ == 11 and offset == 0x440 and flags >> 16 & 0x10
assert b[external:b.index(b'\0', external)] == b'OnSpawnedZombieDeath'
# Actual CCommentaryZombieSpawner DeathNotice slot104 ->3d1da0.
assert struct.unpack_from('<I', b, 0xbebac8 + 0x104)[0] == 0x3d1da0
assert b[0x3d1da9:0x3d1db2] == bytes.fromhex('f6804c010000017406')
assert b[0x3d1dbb:0x3d1dbf] == bytes.fromhex('89442404')
assert b[0x3d1dc9:0x3d1dd2] == bytes.fromhex('895424080540040000')
call(0x3d1dd5, 0x62df10)
# Actual input assigns the successful spawned entity's owner after naming.
assert b[0x3d19cf:0x3d19d9] == bytes.fromhex('897c2404891424ff5050')
# Infected main vtable slot50 resolves to the native owner setter (handle220).
assert struct.unpack_from('<I', b, 0xd11e68 + 0x50)[0] == 0x5f2720

commentary = s.split('class CCommentaryZombieSpawner : public CPointEntity', 1)[1]
assert 'IGameEventListener2' not in commentary and 'm_spawned' not in commentary
assert 'void DeathNotice( CBaseEntity *zombie ) OVERRIDE' in commentary
assert commentary.index('zombie->IsEFlagSet( EFL_KILLME )') < commentary.index('m_OnSpawnedZombieDeath.FireOutput( zombie, this )')
assert 'zombie->SetOwnerEntity( this )' in commentary
nextbot = (ROOT / 'game/server/NextBot/NextBot.cpp').read_bytes().decode('latin1')
assert 'GetOwnerEntity()->DeathNotice( this )' in nextbot
assert 'BaseClass::Event_Killed( info )' in (ROOT / 'game/shared/terror/ZombieBot/Infected/Infected.cpp').read_bytes().decode('latin1')
print('PASS: nine spawn records/contexts, native percentage selection, failure-vs-no-selection handle lifetime, class dispatch and commentary DeathNotice route. Tank offers, special-player notice timing and full runtime parity remain unverified.')
