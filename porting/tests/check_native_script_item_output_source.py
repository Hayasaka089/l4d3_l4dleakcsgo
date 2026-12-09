"""Original scripted_item_drop output/interface and port path; no build/game."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
s = (ROOT / 'game/server/item_world.cpp').read_bytes().decode('latin1')
player = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1')
h = (ROOT / 'game/server/terror/TerrorPlayer.h').read_bytes().decode('latin1')
base = (ROOT / 'game/server/player.h').read_bytes().decode('latin1')

typ, member, offset, flags, external = struct.unpack_from('<5I', b, 0xf2d940)
assert typ == 11 and offset == 0x1448 and flags >> 16 & 0x10
assert b[external:b.index(b'\0', external)] == b'OnPlayerPickup'
# Native main vtable and IPlayerPickupVPhysics thunk slot2 both reach helper.
assert struct.unpack_from('<I', b, 0xc85e48 + 0x3b4)[0] == 0x6d3500
assert struct.unpack_from('<I', b, 0xc86210 + 8)[0] == 0x6d3530
assert b[0x6d3530:0x6d3538] == bytes.fromhex('816c2404f4130000')
assert b[0x6d3538] == 0xeb
assert 0x6d353a + struct.unpack_from('<b', b, 0x6d3539)[0] == 0x6d3500
# Callback: player second argument -> activator, this -> caller, delay0.
assert b[0x6d3509:0x6d3521] == bytes.fromhex('c744240c000000008b550c89442408054814000089542404')
assert b[0x6d3524] == 0xe8
assert 0x6d3529 + struct.unpack_from('<i', b, 0x6d3525)[0] == 0x62df10
# Script item MyTouch differs from CItem's false implementation.
assert struct.unpack_from('<I', b, 0xc85a48 + 0x3ac)[0] == 0x6d4dd0
assert struct.unpack_from('<I', b, 0xc85e48 + 0x3ac)[0] == 0x6d4de0
assert b[0x6d4de1:0x6d4de6] == bytes.fromhex('b801000000')

# Configurable weapon spawners inherit CItem's cache output, while
# their MyTouch override rejects the ordinary successful-touch route.
assert b[0x8c849f:0x8c84a9] == bytes.fromhex('c7052810f5003810f500')
assert b[0x8c7d3f:0x8c7d49] == bytes.fromhex('c7054410f50098dcf200')
for address, name, offset in ((0xf2db80, b'OnPlayerTouch', 0x13f8),
                              (0xf2dbc0, b'OnCacheInteraction', 0x1414)):
    kind, _, field, flags, external = struct.unpack_from('<5I', b, address)
    assert kind == 11 and field == offset and flags >> 16 & 0x10
    assert b[external:b.index(b'\0', external)] == name
assert struct.unpack_from('<I', b, 0xce0668 + 0x3ac)[0] == 0x8cb2a0
assert b[0x8cb2a0:0x8cb2a7] == bytes.fromhex('5531c089e55dc3')
assert struct.unpack_from('<I', b, 0xce0668 + 0x3b4)[0] == 0x6d37c0
assert b[0x6d37ca:0x6d37eb] == bytes.fromhex(
    'c744240c000000008b450c895c2408894424048d8314140000890424e825a7f5ff'
)

item = s.split('class CScriptItem : public CItem', 1)[1]
assert 'LINK_ENTITY_TO_CLASS( scripted_item_drop, CScriptItem )' in item
assert 'DEFINE_OUTPUT( m_OnPlayerPickup, "OnPlayerPickup" )' in item
callback = item.split('void OnPhysGunPickup(', 1)[1].split('private:', 1)[0]
assert 'm_OnPlayerPickup.FireOutput( player, this )' in callback
assert 'BaseClass::OnPhysGunPickup' not in callback
assert 'bool MyTouch( CBasePlayer * ) OVERRIDE' in item
assert 'virtual void\t\t\tPickupObject( CBaseEntity *pObject, bool bLimitMassAndSize = true )' in base
assert 'void PickupObject( CBaseEntity *pObject, bool bLimitMassAndSize = true ) OVERRIDE' in h
pickup = player.split('void CTerrorPlayer::PickupObject(', 1)[1].split('void CTerrorPlayer::ForceDropOfCarriedPhysObjects', 1)[0]
assert pickup.index('item->GetOwner() != this') < pickup.index('Pickup_OnPhysGunPickup( pObject, this, PICKED_UP_BY_PLAYER )')
assert 'pPlayer->PickupObject( this )' in s
assert '#ifdef TERROR' in s[:s.index('class CScriptItem')]
print('PASS: native script-item record/interface thunk, player/item output contexts and actual virtual pickup/callback path. Generic model handling, complete CItem behavior and runtime remain unverified.')

spawners = (ROOT / 'game/shared/terror/weapons/l4d_weapon_spawn.cpp').read_text()
physical = spawners.split('bool CWeaponSpawn::OnPhysicalPickup(', 1)[1].split('void NotifyWeaponSpawnerPickup(', 1)[0]
assert 'DEFINE_OUTPUT( m_OnCacheInteraction, "OnCacheInteraction" )' in spawners
assert 'object != weapon->m_hCarriedProp.Get()' in physical
assert 'GetPhysicalSpawnItem()' in physical
assert 'DEFINE_OUTPUT( m_OnPlayerTouch, "OnPlayerTouch" )' in spawners
assert 'm_OnPlayerTouch.FireOutput' not in spawners
for vtable in (0xce0228, 0xce0668, 0xce0ac8, 0xce5988, 0xce66a8,
               0xce7828, 0xce8548, 0xce96c8, 0xce9b48):
    assert struct.unpack_from('<I', b, vtable + 0x3ac)[0] == 0x8cb2a0
assert 'm_OnCacheInteraction.FireOutput( player, this )' in physical
equip = spawners.split('void CWeaponSpawn::OnWeaponPickedUp(', 1)[1].split('void CWeaponSpawn::OnWeaponDestroyed(', 1)[0]
assert 'OnCacheInteraction' not in equip
dispatcher = (ROOT / 'game/server/player_pickup.cpp').read_text()
assert 'NotifyWeaponSpawnerPhysicalPickup( pPickedUpObject, pPlayer )' in dispatcher
assert 'NotifyWeaponSpawnerPhysicalPickup( pObject, this )' in pickup
print('PASS: native spawner cache output and both physical pickup dispatch paths in source.')
