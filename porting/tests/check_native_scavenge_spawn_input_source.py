"""Native Scavenge SpawnItem admission and carried-item pickup output dispatch."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/shared/terror/weapons/l4d_weapon_spawn.cpp').read_text()

def call(at, target):
    assert b[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', b, at + 1)[0] == target

# The input descriptor points directly to the spawning routine.
assert struct.unpack_from('<I', b, 0xf50b40 + 24)[0] == 0x8c7300
# Routine begins by resolving current weapon class, validating that class,
# then creating a new entity. No prior-item handle admission check in between.
assert b[0x8c7309:0x8c7317] == bytes.fromhex('8b75088b06893424ff90cc030000')
call(0x8c731c, 0x42fb00)
assert b[0x8c7321:0x8c7329] == bytes.fromhex('85c00f84ea010000')
call(0x8c732c, 0x42fa80)
assert b[0x8c7331:0x8c7341] == bytes.fromhex('c744240801000000c7442404ffffffff')
call(0x8c7346, 0x6e00c0)
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
spawn = native.split('//===== FUN_008d7300 @', 1)[1].split('//=====', 1)[0]
assert spawn.index('FUN_006f00c0') < spawn.index('param_1[0x51b] = *piVar5')

port = s.split('void CWeaponScavengeItemSpawn::SpawnItem()', 1)[1].split('void CWeaponScavengeItemSpawn::ItemThink()', 1)[0]
assert 'if ( m_hSpawnedItem )' not in port.split('m_hSpawnedItem = CreateEntityByName', 1)[0]
assert 'UTIL_Remove' not in port
assert 'm_hSpawnedItem = CreateEntityByName( pszItemName )' in port
assert port.index('DispatchSpawn') < port.index('SetScavengeItemSpawner( this )')
think = s.split('void CWeaponScavengeItemSpawn::ItemThink()', 1)[1].split('void CWeaponScavengeItemSpawn::ConsumeItem', 1)[0]
assert think.index('if ( !m_spawnedOnce && !m_hSpawnedItem )') < think.index('SpawnItem()')
assert 'SetThink( NULL )' in think and 'SetNextThink' not in think
# Native output declaration plus its indirect, named dispatch from carried Equip.
typ, member, offset, flags, external = struct.unpack_from('<5I', b, 0xf50c00)
assert typ == 11 and offset == 0x1470 and flags >> 16 & 0x10
assert b[external:b.index(b'\0', external)] == b'OnItemPickedUp'
assert struct.unpack_from('<I', b, 0xc29f28 + 0x3b0)[0] == 0x528910
assert struct.unpack_from('<I', b, 0xc29f28 + 0x728)[0] == 0x528a90
assert struct.unpack_from('<I', b, 0xc29f28 + 0x72c)[0] == 0x5211f0
# Equip reads the spawn-owner through a virtual getter; null owner skips event.
assert b[0x528924:0x52892a] == bytes.fromhex('ff902c070000')
for at, slot in ((0x528938, 0x14), (0x528940, 0x10), (0x528948, 0x0c)):
    assert b[at:at+8] == bytes([0xc7, 0x44, 0x24, slot, 0, 0, 0, 0])
name = struct.unpack_from('<I', b, 0x528958)[0]
assert b[name:b.index(b'\0',name)] == b'OnItemPickedUp'
call(0x528974, 0x5f52c0)  # FireNamedOutput, NOT polling or direct event call
call(0x528a74, 0x5215e0)  # then its base Equip
assert b[0x528ab9:0x528abf] == bytes.fromhex('8983f8170000')  # owner EHANDLE
pickup = native.split('//===== FUN_00538910 @', 1)[1].split('//=====', 1)[0]
assert '"OnItemPickedUp",local_30,0,0,0' in pickup
lookup = native.split('//===== FUN_006052c0 @', 1)[1].split('//=====', 1)[0]
assert 'FUN_00605220' in lookup and 'FUN_0063c580' in lookup

carried = (ROOT / 'game/shared/terror/weapons/l4d_carryable_items.cpp').read_text()
header = (ROOT / 'game/shared/terror/weapons/l4d_carryable_items.h').read_text()
equip = carried.split('void CGasCan::Equip(', 1)[1].split('#endif', 1)[0]
assert 'spawner->FireNamedOutput( "OnItemPickedUp", value, NULL, NULL, 0.0f )' in equip
assert equip.index('FireNamedOutput') < equip.index('BaseClass::Equip( owner )')
assert 'DEFINE_FIELD( m_hScavengeItemSpawner, FIELD_EHANDLE )' in carried
assert 'EHANDLE m_hScavengeItemSpawner' in header
assert 'class CGasCan : public CCarriedProp\n' in header
# The original cola table inherits the carried base but DOES NOT use gascan Equip.
assert struct.unpack_from('<I', b, 0xc282c8 + 0x3b0)[0] == 0x5215e0
assert 'void CCarriedProp::Equip' not in carried
assert 'm_pickedUp' not in s
assert 'm_OnItemPickedUp.FireOutput' not in s and 'GetOwner' not in think
# The existing successful inventory route invokes the weapon virtual.
assert 'pWeapon->Equip( this )' in (ROOT / 'game/server/basecombatcharacter.cpp').read_text()
# Destruction fires OnKilled before queuing a respawn at the specific generator.
call(0x528fe5, 0x62df10)
assert b[0x528fef:0x528ff5] == bytes.fromhex('ff902c070000')
assert b[0x528ff7:0x528ff9] == bytes.fromhex('745b')  # absent owner skips queue
assert b[0x528ff9:0x528fff] == bytes.fromhex('8b15bc57ff00')
assert b[0x528fff:0x529004] == bytes.fromhex('f30f10422c')  # convar value
assert b[0x52900c:0x529010] == bytes.fromhex('895c2418')  # caller this
assert b[0x529010:0x529014] == bytes.fromhex('895c2414')  # activator this
name = struct.unpack_from('<I', b, 0x529022)[0]
assert b[name:b.index(0,name)] == b'SpawnItem'
call(0x52904f, 0x62c9b0)  # CEventQueue::AddEvent(entity,...)
call(0x5290b4, 0x5f02d0)  # base Event_Killed afterwards
name = struct.unpack_from('<I', b, 0x3ad687)[0]
default = struct.unpack_from('<I', b, 0x3ad67f)[0]
assert b[name:b.index(0,name)] == b'scavenge_item_respawn_delay'
assert b[default:b.index(0,default)] == b'20'
death = carried.split('void CGasCan::Event_Killed(',1)[1].split('#else',1)[0]
assert death.index('m_OnKilled.FireOutput( this, this )') < death.index('GetScavengeItemSpawner()') < death.index('g_EventQueue.AddEvent') < death.index('BaseClass::Event_Killed( info )')
assert 'scavenge_item_respawn_delay.GetFloat(), this, this' in death
assert 'HasSpawnFlags' not in death  # original queue has no infinite-supply gate
consume = s.split('void CWeaponScavengeItemSpawn::ConsumeItem(',1)[1].split('void CWeaponScavengeItemSpawn::UpdateOnRemove()',1)[0]
assert 'SpawnItem' not in consume and 'SetNextThink' not in consume
assert 'm_respawnTime' not in s and 'scavenge_item_respawn_delay' not in s
print('PASS: native explicit SpawnItem, gascan pickup contexts, destruction output -> owner-specific delayed SpawnItem -> base death; no generic disappearance/pour respawn. Initial Director cluster population, other carried behavior and runtime parity remain unverified.')
