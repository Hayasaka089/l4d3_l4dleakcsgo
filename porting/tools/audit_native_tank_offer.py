"""Inspect original Tank offer dependencies and report real port gaps. No build/VM."""
from pathlib import Path
import json
import struct

ROOT = Path(__file__).resolve().parents[2]
BINARY = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')
b = BINARY.read_bytes()


def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target


def string(at):
    return b[at:b.index(0, at)].decode()


def source(path):
    return (ROOT / path).read_bytes().decode('latin1')


# Actual map input retains EBX (the created Tank) after the offer call.
call(0x8c508a, 0x862cd0)
assert b[0x8c5083:0x8c5087] == bytes.fromhex('895c2404')
assert b[0x8c508f] == 0xe9
assert 0x8c5094 + struct.unpack_from('<i', b, 0x8c5090)[0] == 0x8c4e50
call(0x862d9b, 0x8629f0)
call(0x862a05, 0x862960)
call(0x862a3b, 0xad00f0)
call(0x8629ce, 0xad0140)
# RTTI confirms that the pending entity suspension is specific to Tank.
assert string(struct.unpack_from('<I', b, 0xd29190)[0]) == '4Tank'
assert struct.unpack_from('<I', b, 0xd29248 + 0x9c)[0] == 0x5f7c90
assert struct.unpack_from('<I', b, 0xd29248 + 0xa0)[0] == 0x3cfff0
# Single human offers use0.01 seconds; multi-human/forced offers use the cvar.
assert b[0x862ed3:0x862edd] == bytes.fromhex('c7867c0100000ad7233c')

variables = []
for name_at, name, default_at, default in (
    (0x3a7005, 'director_tank_lottery_entry_time', 0xc13958, '0.1'),
    (0x3a704d, 'director_tank_lottery_selection_time', 0xc13434, '4'),
    (0x3a6ce5, 'director_tank_offer_debug', 0xbfa5c4, '0'),
    (0x3a6fbd, 'director_tank_force_offer', 0xbfa5c4, '0'),
):
    assert string(struct.unpack_from('<I', b, name_at)[0]) == name
    assert string(default_at) == default
    variables.append(dict(name=name, default=default, registration_name_operand=hex(name_at)))

spawner = source('game/server/terror/Director/info_zombie_spawn.cpp')
director = source('game/server/terror/Director.cpp')
entity = source('game/server/baseentity.cpp')
reversible_dormancy = 'void CBaseEntity::SetDormant( bool dormant )' in entity
# Reconcile the earlier gap report with the current source and native handoff.
call(0x8c5065, 0x4f6790)
call(0x86f7b6, 0x862960)
call(0x86f862, 0x4e7060)
call(0x86f95f, 0x9bb220)
call(0x86f8b3, 0x9ba710)
call(0x86f937, 0x9bb220)
call(0x86f545, 0xa48af0)

spawn = spawner.split('void CInfoZombieSpawn::InputSpawnZombie', 1)[1].split('void CInfoZombieSpawn::InputStartleZombie', 1)[0]
stage = director.split('void CDirector::SetTankToOffer', 1)[1].split('void CDirector::OfferTankBot', 1)[0]
clear = director.split('void CDirector::ClearTankOffer', 1)[1].split('void CDirector::SetTankToOffer', 1)[0]
assert spawn.index('OfferTankBot( ToTerrorPlayer( spawned ), true )') < spawn.index('FireOutput( inputData.pActivator, this )')
assert 'm_hSpawnedZombie = spawned;' in spawn
assert 'spawned = candidate;' not in spawn
assert reversible_dormancy and 'tank->SetDormant( true )' in stage and 'tank->SetDormant( false )' in clear

gaps = [
    dict(contract='Director lottery recipient preparation and transfer',
         native='86f95f -> 9bb220; 86f8b3 -> 9ba710; fallback 86f937 -> 9bb220 and 86f545 -> a48af0',
         action='Compare preparation, original-donor takeover, and fallback transfer separately with the shared ReplaceTank implementation.'),
]
verified_source = [
    'Spawner sends the original spawned Tank to the deferred Director offer and retains its last-spawn handle. Map output uses the input activator and spawner caller.',
    'Director stage and clear call reversible dormancy on the pending Tank bot.',
]
report = dict(binary=str(BINARY), address_space='ELF VA/file offsets; Ghidra addresses add0x10000',
              verified_convars=variables, verified_source=verified_source, gaps=gaps,
              complete=False, runtime_verified=False)
out = ROOT / 'porting/logs/native_tank_offer_audit.json'
out.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
print(f'Native Tank offer audit: {len(gaps)} unresolved lifecycle contracts; original call/RTTI/timing evidence verified. No build or VM.')
