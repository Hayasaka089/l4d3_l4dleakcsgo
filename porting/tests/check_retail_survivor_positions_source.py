"""Native named/ordered placement and authored map-position preservation."""
from pathlib import Path
import json
import struct
import xml.etree.ElementTree as ET
ROOT=Path(__file__).resolve().parents[2]
native=Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
def function(name):
    a=native.index('//===== FUN_'+name)
    b=native.find('//===== ',a+15)
    return native[a:b]
original=function('0088a780')
assert 'qsort(local_54,local_48,4,FUN_00870e90)' in original
assert 'FUN_009af990(piVar1,*(undefined4 *)((int)local_54 + local_7c * 4))' in original
assert 'local_7c = local_7c + 1' in original
assert 'return *(int *)(*param_2 + 0x440) < *(int *)(*param_1 + 0x440)' in function('00870e90')
# Decompiler incorrectly marks dynamic_cast noreturn. The real instructions
# continue and split name-nonempty points into a different list before sorting.
binary=Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
assert binary[0x87a82f:0x87a835] == bytes.fromhex('897424087414')
# A successful named assignment bypasses ordered consumption (jne0x87a9ea).
assert binary[0x87a9c3:0x87a9c9] == bytes.fromhex('807d90007521')
source=(ROOT/'game/server/terror/SurvivorCamera.cpp').read_text(encoding='utf-8')
force=source[source.index('void ForceSurvivorIntroPositions()'):source.index('void CTerrorPlayer::InputTeleportToSurvivorPosition')]
assert 'CUtlVector<CSurvivorPosition *> named, ordered' in force
assert 'MatchesGameMode()' not in force
assert 'STRING( position->m_survivorName )[0]' in force
assert 'SortSurvivorPositions( ordered );' in force
assert 'if ( !assigned && player->GetTeamNumber() == TEAM_SURVIVOR && nextPosition < ordered.Count() )' in force
assert 'ordered[nextPosition++]->PlacePlayer( player )' in force
assert 'positions[slot - 1]->m_order > position->m_order' in source
assert force.count('named[n]->PlacePlayer( player, true )')==1
assert 'later authored matches win' in force
# Unlike ordinary spawn selection, ForceSurvivorPositions never calls the
# GameMode getter. Inspect the original instruction stream past the bad
# noreturn annotations, and the sequence/concept branch it hid as well.
def direct_calls(begin, end):
    calls=[]
    for address in range(begin, end-4):
        if binary[address] == 0xe8:
            calls.append(address+5+struct.unpack_from('<i',binary,address+1)[0])
    return calls
assert 0x4e7520 in direct_calls(0x87a780,0x87ab81)
assert 0x4e7550 not in direct_calls(0x87a780,0x87ab81)
assert 0x4e7530 in direct_calls(0x87a91e,0x87a93d)
assert 0x4e7540 in direct_calls(0x87ab10,0x87ab7c)
# Typeinfo-backed CTerrorPlayer vtable resolves the concept call to
# SpeakIfAllowed, not EmitSound/PlayScene (native export009f5010).
assert binary[0xd0b36f:0xd0b37f] == b'13CTerrorPlayer\0'
assert struct.unpack_from('<I',binary,0xd0b6a8+0x7b4)[0] == 0x9e5010
assert 'SpeakIfAllowed( %s, %d )' in function('009f5010')
assert binary[0x87ab6b:0x87ab73] == bytes.fromhex('c744240803000000')
assert 'DEFINE_KEYFIELD( m_survivorConcept, FIELD_STRING, "SurvivorConcept" )' in source
assert 'DEFINE_KEYFIELD( m_hideWeapons, FIELD_BOOLEAN, "HideWeapons" )' in source
placement=source.split('void CSurvivorPosition::PlacePlayer(',1)[1].split('void CSurvivorPosition::InputSetViewControl',1)[0]
assert 'playNamedIntro ? STRING( m_introSequence ) : ""' in placement
assert 'playNamedIntro && !sequenceName[0] && m_survivorConcept != NULL_STRING' in placement
assert 'player->SpeakIfAllowed( STRING( m_survivorConcept ), NULL, true, /*scripted=*/true )' in placement
assert 'player->SetSurvivorPositionHidingWeapons( m_hideWeapons )' in placement
teleport=source.split('void CTerrorPlayer::InputTeleportToSurvivorPosition',1)[1].split('void CTerrorPlayer::InputReleaseFromSurvivorPosition',1)[0]
assert 'MatchesGameMode()' not in teleport
# Recover input ownership from the real datamap, not guessed nearby addresses.
assert struct.unpack_from('<I',binary,0xf0cea0+0x18)[0] == 0x4e71f0
assert struct.unpack_from('<I',binary,0xf51f00+0x18)[0] == 0x99fd10
assert struct.unpack_from('<I',binary,0xf51f40+0x18)[0] == 0x99fe60
view_input=function('004f71f0')
assert '*(uint *)(param_1 + 0x444)' in view_input
assert '(piVar2,"Enable",uVar5,0,local_30,0)' in view_input
forward=source.split('void CSurvivorPosition::InputSetViewControl',1)[1].split('static void SortSurvivorPositions',1)[0]
assert 'target->AcceptInput( "Enable", m_player.Get(), NULL, empty, 0 )' in forward
assert 'MatchesGameMode' not in forward and 'Assign' not in forward
assert 'dynamic_cast' not in forward
assert 'void Assign()' not in source
# The native Teleport input also plays its sequence/concept. Previous port
# notes misidentified an address inside the setter as the input entry point.
assert 0x99f990 in direct_calls(0x99fd10,0x99fe60)
assert 0x4e7530 in direct_calls(0x99fd10,0x99fe60)
assert 0x4e7540 in direct_calls(0x99fd10,0x99fe60)
assert 'position->PlacePlayer( this, true )' in teleport
assert 'IsSurvivor()' not in teleport and 'IsDominated' not in teleport
assert 'FUN_009af990(param_1,0)' in function('009afe60')
assert 'FUN_00515190()' in function('009afe60')
assert 'previous->m_player = NULL' in placement
assert placement.index('player->SetParent( NULL )') < placement.index('player->Teleport(') < placement.index('player->SetParent( this )')
assert 'player->m_Local.m_iHideHUD |= SURVIVOR_POSITION_HIDEHUD' in placement
release=source.split('static void ReleaseSurvivorPosition(',1)[1].split('void CTerrorPlayer::InputReleaseFromSurvivorPosition',1)[0]
assert release.index('SetParent( NULL )') < release.index('Teleport( &origin, &angles, &vec3_origin )')
assert 'm_Local.m_iHideHUD &= ~SURVIVOR_POSITION_HIDEHUD' in release
assert 'SetPlayerPositionEntity( NULL )' in release
assert 'if ( !assigned )' not in release
assert sum(1<<bit for bit in (0,1,3,4,5,6,8,9,10)) == 0x77b
# Native m_order uses 4 unsigned bits; keep actual class/table identity so
# client-side position handles retain the original type as well as transform.
assert binary[0x4e7657:0x4e7667] == bytes.fromhex('c744241401000000c744241004000000')
assert 'IMPLEMENT_SERVERCLASS_ST( CSurvivorPosition, DT_SurvivorPosition )' in source
assert 'SendPropInt( SENDINFO( m_order ), 4, SPROP_UNSIGNED )' in source
position_client=(ROOT/'game/client/terror/SurvivorCamera.cpp').read_text(encoding='utf-8')
assert 'IMPLEMENT_CLIENTCLASS_DT( C_SurvivorPosition, DT_SurvivorPosition, CSurvivorPosition )' in position_client
assert 'RecvPropInt( RECVINFO( m_order ) )' in position_client
assert '$SRCDIR/game/client/terror/SurvivorCamera.cpp' in (ROOT/'game/client/terror_native_sources.vpc').read_text(encoding='utf-8')
ns={'ms':'http://schemas.microsoft.com/developer/msbuild/2003'}
for project in ('game/client/client_terror.vcxproj', 'game/client/client_terror.vcxproj.filters'):
    xml=ET.parse(ROOT/project)
    assert any(item.get('Include') == r'terror\SurvivorCamera.cpp' for item in xml.findall('.//ms:ClCompile',ns))
# Original camera input/virtual implementation, including code hidden behind
# the decompiler's bad noreturn annotations.
assert struct.unpack_from('<I',binary,0xf521c0+0x18)[0] == 0x9f63e0
assert struct.unpack_from('<I',binary,0xf521c0)[0] == 2  # FIELD_STRING
assert struct.unpack_from('<I',binary,0xd0ea48+0x324)[0] == 0x9f6630
assert struct.unpack_from('<I',binary,0xd0ea48+0x328)[0] == 0x9f6520
assert struct.unpack_from('<I',binary,0xd0ea48+0x330)[0] == 0x9f62c0
assert binary[0x9f62c8:0x9f62cf] == bytes.fromhex('c7450c9a99193e')  # bias0.15
assert 0xbaf540 in direct_calls(0x9f6ca0,0x9f6e40)  # quaternion slerp
assert 0x9f6a70 in direct_calls(0x9f6ca0,0x9f6e40)  # position/arrival
assert binary[0x9f7a27:0x9f7a31] == bytes.fromhex('c783700400000000803f')  # FOV rate1
camera=source.split('class CSurvivorPosition :',1)[0]
assert 'DEFINE_INPUTFUNC( FIELD_STRING, "Enable", InputEnable )' in camera
assert 'target ? target : data.pActivator' in camera
assert 'm_wasHudHidden' not in camera and 'HIDEHUD_ALL' not in camera
assert 'player->ShowViewModel( false )' in camera
assert 'm_player->ShowViewModel( true )' in camera
assert 'player->ClearZoomOwner()' in camera
assert 'm_player->SetFOV( this, 0, m_fovRate )' in camera
start=camera.split('void CSurvivorCamera::InputStartMovement',1)[1].split('void CSurvivorCamera::CameraThink',1)[0]
assert 'SetMoveType( MOVETYPE_NOCLIP )' in start and 'SetParent( NULL )' in start
assert 'SetFOV(' not in start
assert 'Bias( t, 0.15f )' in camera
assert 'QuaternionSlerp( start, target, t, interpolated )' in camera
assert 'SetAbsVelocity( ( next - GetAbsOrigin() ) / gpGlobals->frametime )' in camera
assert 'm_moveTarget->EyeAngles()' not in start + camera
assert 'QAngle destinationAngles = m_moveTarget->GetAbsAngles();' in camera
shared_player = (ROOT/'game/shared/baseplayer_shared.cpp').read_text(encoding='utf-8', errors='replace')
player_eye = shared_player.split('Vector CBasePlayer::EyePosition( )', 1)[1].split('\n}', 1)[0]
assert 'return GetViewEntity()->EyePosition();' in player_eye
assert 'm_moveTarget->CBaseEntity::EyePosition();' in camera
assert 'm_moveTarget->EyePosition()' not in camera
assert 'AngleQuaternion( destinationAngles, target )' in camera
assert 'SetAbsAngles( destinationAngles )' in camera
arrival=camera.split('if ( t >= 1.0f )',1)[1].split('// Retail 0x9f6a70',1)[0]
assert 'if ( m_disableOnArrival )' in arrival
assert arrival.index('SetAbsOrigin( destination )') < arrival.index('SetNextThink( gpGlobals->curtime + TICK_INTERVAL )')
assert arrival.index('SnapEyeAngles( handoffAngles )') < arrival.index('Disable();')
# Native camera keeps assigned player, movement target, activity and motion
# phase separate. Explicit Disable clears target; automatic arrival does not.
camera_header=(ROOT/'game/server/terror/SurvivorCamera.h').read_text(encoding='utf-8')
assert 'm_enabled ? FL_EDICT_ALWAYS : FL_EDICT_DONTSEND' in camera_header
assert 'CHandle<CTerrorPlayer> m_moveTarget' in camera_header
spawn_camera=camera.split('void CSurvivorCamera::Spawn()',1)[1].split('void CSurvivorCamera::EnableFor',1)[0]
assert 'm_disableOnArrival = HasSpawnFlags( 1 )' in spawn_camera
assert 'm_enabled = false' in spawn_camera and 'm_moving = false' in spawn_camera
assert 'SetRenderAlpha( 0 )' in spawn_camera
base_entity_header=(ROOT/'game/server/baseentity.h').read_text(encoding='utf-8',errors='replace')
assert 'void SetRenderAlpha( byte a );' in base_entity_header
assert 'SetRenderColorA(' not in camera
enable_camera=camera.split('void CSurvivorCamera::EnableFor',1)[1].split('void CSurvivorCamera::Disable()',1)[0]
assert 'm_player = player' in enable_camera and 'm_moveTarget = player' in enable_camera
assert 'm_enabled = true' in enable_camera
assert 'if ( m_moving )\n\t\tSetThink( &CSurvivorCamera::CameraThink )' in enable_camera
assert 'm_moveStart =' not in enable_camera and 'm_moving = false' not in enable_camera
disable_camera=camera.split('void CSurvivorCamera::Disable()',1)[1].split('void CSurvivorCamera::UpdateOnRemove()',1)[0]
assert 'm_enabled = false' in disable_camera
assert 'm_player = NULL' not in disable_camera and 'm_moveTarget = NULL' not in disable_camera
assert 'm_moving = false' not in disable_camera
disable_input=camera.split('void CSurvivorCamera::InputDisable',1)[1].split('void CSurvivorCamera::InputStartMovement',1)[0]
assert disable_input.index('m_moveTarget = NULL') < disable_input.index('Disable()')
assert 'm_moving = true' in start and 'm_moving = false' in camera
# Native Spawn caches flag1 at0x441, Enable sets active0x440 and checks
# moving0x442, explicit Disable clears target0x464 but retains player0x468.
assert binary[0x9f6881:0x9f6887] == bytes.fromhex('888341040000')
assert binary[0x9f61da:0x9f61e1] == bytes.fromhex('c6834004000001')
assert binary[0x9f61f1:0x9f61f8] == bytes.fromhex('80bb4204000000')
assert 'param_1[0x119] = -1' in function('00a06120')
assert '*(undefined1 *)(param_1 + 0x440) = 0' in function('00a06240')
assert 'FUN_006078b0(param_1,0x10)' in function('00a062e0')
assert 'FUN_006078b0(param_1,8)' in function('00a062e0')
# Native camera datamap has two keys, three inputs and one think record.
# Do not serialize invented movement/ownership fields into saved games.
camera_map=camera.split('BEGIN_DATADESC( CSurvivorCamera )',1)[1].split('END_DATADESC()',1)[0]
assert [struct.unpack_from('<I',binary,0xf52140+i*64)[0] for i in range(6)] == [1,1,2,0,0,0]
assert [struct.unpack_from('<I',binary,0xf52140+i*64+12)[0]>>16 for i in range(6)] == [6,6,8,8,8,32]
assert camera_map.count('DEFINE_') == 6 and 'DEFINE_FIELD(' not in camera_map
server=(ROOT/'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')
client=(ROOT/'game/client/terror/ClientTerrorPlayer.cpp').read_text(encoding='utf-8')
assert 'SendPropBool( SENDINFO( m_bSurvivorPositionHidingWeapons ) )' in server
assert 'RecvPropBool( RECVINFO( m_bSurvivorPositionHidingWeapons ) )' in client
assert 'DEFINE_FIELD( m_bSurvivorPositionHidingWeapons, FIELD_BOOLEAN )' in server
assert 'FIELD( bool, m_bSurvivorPositionHidingWeapons )' in server
assert 'IsSurvivorPositionHidingWeapons()' in client
for path in ('game/client/c_baseviewmodel.cpp', 'game/shared/basecombatweapon_shared.cpp', 'game/shared/terror/weapons/TerrorWeapon.cpp'):
    assert 'IsSurvivorPositionHidingWeapons()' in (ROOT/path).read_text(encoding='utf-8',errors='replace')
nav=(ROOT/'game/server/terror/terror_nav_mesh.cpp').read_text(encoding='utf-8')
assert '!player->IsAlive() || player->GetPositionEntity()' in nav
rules=(ROOT/'game/shared/terror/TerrorGameRules.cpp').read_text(encoding='utf-8')
spawn=rules[rules.index('CBaseEntity *CTerrorGameRules::GetPlayerSpawnSpot'):rules.index('bool CTerrorGameRules::PlayersAllowedToAttack')]
assert spawn.index('return position;') < spawn.index('pPlayer->SetAbsOrigin(')
assert '!pPlayer->GetPositionEntity() && TheTerrorNavMesh' in spawn
# Ordinary spawn selection is separate from ForceSurvivorPositions: it must
# not freeze actors, and NAV activation must not overwrite the chosen marker.
retail_spawn=function('00901150')
assert 'iVar6 = FUN_004f7550()' in retail_spawn
assert 'bVar2 == local_7d' in retail_spawn
assert 'local_7d = local_7d ^ 1' in retail_spawn
assert 'DAT_00f61100 = DAT_00f61100 + 1' in retail_spawn
assert '0x800' in retail_spawn
assert binary[0xd44a59:0xd44a5e] == b'base\x00'
selection=source.split('CBaseEntity *SelectSurvivorSpawnPosition(',1)[1].split('void CSurvivorPosition::PlacePlayer',1)[0]
assert 'checkpoint == !survival' in selection
assert 'scoped.IsEmpty() ? generic : scoped' in selection
assert 'GetNearestNavArea( position, 0, 10000.0f )' in selection
assert '++nextPosition >= positions.Count()' in selection
assert 'FL_FROZEN' not in selection and 'SetPlayerPositionEntity' not in selection
assert spawn.index('SelectSurvivorSpawnPosition') < spawn.index('FindSurvivorStartPosition')
activation=nav.split('void TerrorNavMesh::OnServerActivate',1)[1].split('void TerrorNavMesh::OnRoundRestart',1)[0]
assert activation.index('SelectSurvivorSpawnPosition') < activation.index('FindSurvivorStartPosition')
# Concrete supplied-map regression: four anonymous survival positions used
# to fail character-name matching entirely. Scavenge points remain separate.
inventory=json.loads((ROOT/'porting/logs/l4d2_mode_map_spawn_inventory.json').read_text(encoding='utf-8'))
park=next(m for m in inventory['maps'] if m['map']=='c5m2_park_d')
positions=[p for p in park['survivor_positions'] if p['GameMode']=='survival' and not p['SurvivorName']]
assert len(positions)==4
assert len({p['origin'] for p in positions})==4
assert all(p['Order']=='1' for p in positions)
# Steam Win32 client.dll retains the fly command callbacks and the
# C_TerrorPlayer virtual that samples the keyframes for the view.
win_client = Path('C:/ReverseEngineering/L4D2/Steam_Win32_20261127/input/client.dll').read_bytes()
pe, = struct.unpack_from('<I', win_client, 0x3c)
section_count, = struct.unpack_from('<H', win_client, pe + 6)
image_base, = struct.unpack_from('<I', win_client, pe + 52)
optional_bytes, = struct.unpack_from('<H', win_client, pe + 20)
sections = [struct.unpack_from('<4I', win_client, pe + 24 + optional_bytes + i * 40 + 8)
            for i in range(section_count)]

def image_bytes(address, size):
    for _, rva, length, offset in sections:
        index = address - image_base - rva
        if 0 <= index < length:
            return win_client[offset+index:offset+index+size]
    raise ValueError(hex(address))

def image_pointer(address):
    return struct.unpack('<I', image_bytes(address, 4))[0]

fly_source = (ROOT/'game/client/terror/ClientTerrorPlayer.cpp').read_text(encoding='utf-8')
fly_commands = {'fly_add_keyframe': (0x10510c1c, 0x10259f10),
                'fly_clear_all_keyframes': (0x10510c4c, 0x10258d70),
                'fly_show_path': (0x10510cac, 0x102545e0),
                'fly_start': (0x10510c7c, 0x10251700)}
for name, (name_operand, callback) in fly_commands.items():
    assert image_pointer(name_operand - 5) == callback
    assert image_bytes(image_pointer(name_operand), len(name) + 1) == name.encode() + b'\0'
    assert f'CON_COMMAND( {name},' in fly_source
assert image_pointer(0x105b69c4) == 0x10255f70  # C_TerrorPlayer camera virtual
assert image_bytes(image_pointer(0x10510be8), 10) == b'fly_speed\0'
assert image_bytes(image_pointer(0x10510be3), 4) == b'200\0'
assert 's_flyPath.Sample( this, eyeOrigin, eyeAngles )' in fly_source

print('Passed native/source intro placement and handoff, camera eye-position dispatch, and Steam Win32 fly commands.')
