"""Read-only native/source checks for map setup and explicit weapon pickup.

No compiler, game, script VM, deployment or content modification is invoked.
These checks do not prove in-game collision, rendering or mode parity.
"""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path('C:/Program Files (x86)/Steam/steamapps/common/Left 4 Dead 2')


def read(name):
    raw = (ROOT / name).read_bytes()
    try:
        return raw.decode('utf-8').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return raw.decode('cp1252').replace('\r\n', '\n')


# Follow the real shipped c2m1 Survival template chain, rather than inventing
# replacement props or relying on a decompiled VMF's potentially different I/O.
bsp = (RETAIL / 'left4dead2/maps/c2m1_highway.bsp').read_bytes()
assert bsp[:4] == b'VBSP'
version, offset, length, fourcc = struct.unpack_from('<4i', bsp, 8)
assert version == 0 and offset >= 1036 and length > 0
text = bsp[offset:offset + length].decode('latin1')
entities = [dict(re.findall(r'"([^"\n]+)"\s*"([^"\n]*)"', body))
            for body in re.findall(r'\{([^{}]*)\}', text)]
named = lambda name: next(e for e in entities if e.get('targetname') == name)
router = named('gamemode_survival')
assert router['classname'] == 'info_gamemode'
# Outputs can be repeated; inspect the raw entity for both post-I/O outputs.
router_body = next(body for body in re.findall(r'\{([^{}]*)\}', text)
                   if '"gamemode_survival"' in body)
assert 'relay_setup_survival\x1bTrigger\x1b' in router_body
assert any('ptemplate_survival\x1bForceSpawn\x1b' in value
           for value in named('relay_setup_survival').values())
template = named('ptemplate_survival')
assert template['Template01'] == 'survival_props'
assert template['Template02'] == 'survival_brush'
assert any(e.get('targetname') == 'survival_props' and
           'barricade' in e.get('model', '') for e in entities)
assert any(e.get('targetname') == 'survival_brush' and
           e['classname'] == 'func_brush' for e in entities)

native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
script = read('game/server/vscript_server.cpp')
bootstrap = script.split('s_TerrorGameEventCallbacks[] = R"TERRORSCRIPT(', 1)[1].split(')TERRORSCRIPT"', 1)[0].strip()
# EMS reset/help helpers precede this section now. Compare the same event
# callback section on both sides; check_ems_bootstrap_source audits that prefix.
bootstrap = bootstrap[bootstrap.index('function __CollectEventCallbacks'):]
start = native.index(b'function __CollectEventCallbacks')
end = native.index(b'//-----------------------------------------------------------------------------\n// Debug watches', start)
without_trailing_space = lambda value: '\n'.join(line.rstrip() for line in value.strip().splitlines())
assert without_trailing_space(bootstrap) == without_trailing_space(native[start:end].decode('utf-8'))
assert script.index('g_pScriptVM->Run( s_TerrorGameEventCallbacks )') < script.index('VScriptRunScript( "mapspawn"')
assert 'public CGameEventListener' in script
assert 'event->ForEventData( &fields )' in script
for kind in ('String', 'Float', 'Int', 'Bool'):
    assert f'bool Visit{kind}(' in script
term = script.split('void VScriptServerTerm()', 1)[1]
assert term.index('StopListeningForAllEvents()') < term.index('DestroyVM')
assert 'ScriptRegisterFunctionNamed( g_pScriptVM, GetDeveloperLevel, "developer"' in script
assert 'RegisterInstance( &s_TerrorScriptConvars, "Convars" )' in script
# Descriptor macros explicitly specialize a global function template. C2912
# occurs when the macro sits inside the helper's anonymous namespace.
prefix = script[:script.index('BEGIN_SCRIPTDESC_ROOT_NAMED( CTerrorScriptConvars')]
prefix = re.sub(r'R"([A-Za-z_]\w*)\(.*?\)\1"', '', prefix, flags=re.S)
prefix = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', '', prefix, flags=re.S)
assert prefix.count('{') == prefix.count('}'), 'Script descriptor is not at global scope'

server = read('game/server/modelentities.cpp')
client = read('game/client/c_func_brush.cpp')
for name in ('env_player_blocker', 'env_physics_blocker'):
    assert f'LINK_ENTITY_TO_CLASS( {name},' in server
for key in ('boxmins', 'boxmaxs', 'BlockType', 'initialstate', 'mins', 'maxs'):
    assert f'"{key}"' in server
for field in ('m_blockType', 'm_enabled'):
    assert f'SENDINFO( {field} )' in server and f'RECVINFO( {field} )' in client
for mask in ('CONTENTS_TEAM1', '0x80000000u', 'CONTENTS_TEAM2'):
    assert mask in server and mask in client
# Native role-test immediate for all special infected (ELF67bac1).
assert bytes.fromhex('00100080') in native[0x67ba60:0x67bb00]
assert 'if ( group != COLLISION_GROUP_PLAYER_MOVEMENT ) return false;' in client

rules = read('game/shared/terror/TerrorGameRules.cpp')
init = rules.split('void CTerrorGameRules::LevelInitPostEntity()', 1)[1].split('\n}', 1)[0]
assert init.index('ActivateMapGameMode( "PreRoundActivate" )') < init.index('g_EventQueue.ServiceEvents()')
weapon = read('game/shared/terror/weapons/TerrorWeapon.cpp')
use = weapon.split('void CTerrorWeapon::Use(', 1)[1].split('\n}', 1)[0]
assert 'CBaseCombatWeapon::Use( activator, caller, useType, value )' in use
assert 'm_OnPlayerUse.FireOutput' not in use  # Base owns the event, once.
base = read('game/server/basecombatweapon.cpp')
base_use = base.split('void CBaseCombatWeapon::Use(', 1)[1].split('\n}', 1)[0]
# Retail puts the Use activator and caller into the output call unchanged.
# Only after dispatch does it attempt BumpWeapon and choose a pickup route.
assert native[0x5ef1f5:0x5ef213] == bytes.fromhex(
    '8d8690140000c744240c00000000890424897c2408895c2404e8fdec0300'
)
assert native[0x5ef21c:0x5ef226] == bytes.fromhex('ff90ac06000084c0752a')
assert native[0x5ef228:0x5ef23b] == bytes.fromhex('89750c895d08c74510010000008b80ec060000')
assert native[0x5ef250:0x5ef25e] == bytes.fromhex('8b06895d0c8975088b80e4040000')
assert base_use.count('m_OnPlayerUse.FireOutput( pActivator, pCaller )') == 1
assert (base_use.index('if ( pPlayer )') <
        base_use.index('m_OnPlayerUse.FireOutput( pActivator, pCaller )') <
        base_use.index('BumpWeapon( this )') <
        base_use.index('OnPickedUp( pPlayer )'))
terror_fallback = base_use.split('#elif defined(TERROR)', 1)[1]
assert re.search(r'else\s*\{[^}]*pPlayer->PickupObject\( this \);', terror_fallback)
# Retail pickup shares owner/weapon/zero-delay operands across its two outputs.
assert native[0x3fb7f7:0x3fb820] == bytes.fromhex(
    'c744240c0000000084c08b450c897c2408894424040f840e010000'
    '8d87a8140000890424e8f0262300'
)
assert native[0x3fb920:0x3fb935] == bytes.fromhex(
    '8d87c0140000890424e8e2252300c6875814000000'
)
assert native[0x3fb90d:0x3fb914] == bytes.fromhex('c6875814000000')
weapon_base = read('game/shared/basecombatweapon_shared.cpp')
pickup = weapon_base.split('void CBaseCombatWeapon::OnPickedUp(', 1)[1].split('\n}', 1)[0]
assert pickup.count('m_OnPlayerPickup.FireOutput(pNewOwner, this)') == 1
assert pickup.count('m_OnNPCPickup.FireOutput(pNewOwner, this)') == 1
assert (pickup.index('RemoveEffects( EF_ITEM_BLINK )') <
        pickup.index('pNewOwner->IsPlayer()') <
        pickup.index('m_OnPlayerPickup.FireOutput'))
assert (pickup.index('m_OnPlayerPickup.FireOutput') <
        pickup.index('SetName( NULL_STRING )') <
        pickup.index('m_OnNPCPickup.FireOutput') <
        pickup.index('SetRemoveable( false )'))
cs_weapon = read('game/shared/cstrike15/weapon_csbase.cpp')
cs_pickup = cs_weapon.split('void CWeaponCSBase::OnPickedUp(', 1)[1].split('\n}', 1)[0]
assert re.search(r'if \( dynamic_cast<CTerrorWeapon \*>\( this \) \)\s*\{[^}]*'
                 r'CBaseCombatWeapon::OnPickedUp\( pNewOwner \);[^}]*return;', cs_pickup)
player = read('game/server/terror/TerrorPlayer.cpp')
bump = player.split('bool CTerrorPlayer::BumpWeapon(', 1)[1].split('\n}', 1)[0]
assert 'FindUseEntity()' in bump and 'IN_USE' in bump
equip = player.split('void CTerrorPlayer::Weapon_Equip(', 1)[1].split('\n}', 1)[0]
assert 'NotifyWeaponSpawnerPickup( pWeapon, this )' in equip
print('Passed original c2m1 template chain, native event bootstrap, VM lifecycle, predicted blocker wiring and explicit pickup route. Runtime remains unverified.')

# Ammo pile uses clip minus upgraded rounds and directly sets the new reserve.
assert native[0x55d39c:0x55d3ac] == bytes.fromhex(
    'c744240890170000c7442404322cc400'
)
assert native[0x8cd17e:0x8cd18f] == bytes.fromhex(
    '8b8f201400000fb6979017000029d101c8'
)
assert native[0x8cd228:0x8cd23d] == bytes.fromhex(
    '8b7de489742408891c2429cf897c2404e8c314b2ff'
)
spawners = read('game/shared/terror/weapons/l4d_weapon_spawn.cpp')
ammo_use = spawners.split('void CWeaponAmmoSpawn::Use(', 1)[1].split('\n}', 1)[0]
assert 'weapon->Clip1() - weapon->m_nUpgradedPrimaryAmmoLoaded.Get()' in ammo_use
assert 'maximum + weapon->GetMaxClip1() - loadedNormalAmmo' in ammo_use
assert ammo_use.index('SetAmmoCount( targetReserve, ammo )') < ammo_use.index('OnAmmoPickedUp()')
assert 'GiveAmmo(' not in ammo_use
print('Passed native ammo pile reserve arithmetic and pickup notification order.')

# The shipped BSP entity lumps retain these authored Crash Course connections.
# Authored connections establish content compatibility, not native dispatch.
expected_item_spawn = {
    'c9m1_alleys': {595563: (b'weapon_molotov_spawn', b'door_model01')},
    'c9m2_lots': {
        368646: (b'weapon_pipe_bomb_spawn', b'door_breakable05'),
        368648: (b'weapon_molotov_spawn', b'door_breakable05'),
        703258: (b'weapon_pain_pills_spawn', b'door_breakable05'),
        318553: (b'weapon_pipe_bomb_spawn', b'door_breakable01'),
        318555: (b'weapon_molotov_spawn', b'door_breakable01'),
        318557: (b'weapon_molotov_spawn', b'door_breakable01'),
    },
}
for map_name, expected in expected_item_spawn.items():
    with (RETAIL / 'left4dead2_dlc3/maps' / (map_name + '.bsp')).open('rb') as bsp_file:
        header = bsp_file.read(24)
        assert header[:4] == b'VBSP'
        offset, length = struct.unpack_from('<II', header, 12)
        bsp_file.seek(offset)
        entity_lump = bsp_file.read(length)
    found = {}
    for entity in re.findall(rb'\{[^{}]*\}', entity_lump):
        output = re.search(rb'"OnItemSpawn" "([^"\x1b]+)\x1bBreak\x1b\x1b0\x1b-1"', entity)
        if output:
            hammerid = int(re.search(rb'"hammerid" "(\d+)"', entity)[1])
            classname = re.search(rb'"classname" "([^"]+)"', entity)[1]
            found[hammerid] = (classname, output[1])
    assert found == expected
assert b'onitemspawn' not in native.lower()
assert 'DEFINE_OUTPUT( m_OnItemSpawn, "OnItemSpawn" )' in spawners
assert 'm_OnItemSpawn.FireOutput( weapon, this )' in spawners
print('Passed Crash Course BSP OnItemSpawn connection inventory. Native dispatch remains unverified.')
