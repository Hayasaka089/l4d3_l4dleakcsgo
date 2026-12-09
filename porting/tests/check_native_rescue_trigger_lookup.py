"""Pin native rescue-area selection/trigger lookup evidence, without port parity claims."""
from pathlib import Path

b = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()


def expect(address, value):
    expected = bytes.fromhex(value)
    assert b[address:address+len(expected)] == expected, hex(address)


# Challenge mode reads the selected RESCUE_VEHICLE area from the nav mesh.
expect(0x88924e, '8b9804060000')
assert b[0xd2fd77:b.index(b'\0',0xd2fd77)] == b'trigger_multiple'
expect(0x88926c, 'c744240877fdd200')
# First matching authored trigger is retained as an EHANDLE at mode +0x13c.
expect(0x88930d, '89883c010000')
expect(0x889313, '89f0eb0b')
# Bounds compare x/y inclusively; floor of trigger must not be above center Z.
expect(0x8892ba, '72ac')
expect(0x8892c0, '77a6')
expect(0x8892c6, '72a0')
expect(0x8892cc, '779a')
expect(0x8892d7, '0f2f96e8020000')
expect(0x8892de, '7788')
# NAV selects a candidate only for a strictly greater traversal score.
# Initial score -1 means score 0 is eligible; equal scores keep first candidate.
expect(0x974636, 'c7856cffffffffffffff')
expect(0x974645, 'c7800406000000000000')
expect(0x97468b, 'e8807c0000')
expect(0x974693, '3b856cffffff7e15')
expect(0x9746aa, '899704060000')
# Compare API option literals rather than inferring a general finale gate.
for address, name in ((0xcd2840,b'cm_VIPTarget'), (0xcd284d,b'cm_HealingGnome')):
    assert b[address:b.index(b'\0',address)] == name
# Native CGnome RTTI vtable +0x638 is GetWeaponID, returning 27.
assert b[0xc2a6d4:b.index(b'\0',0xc2a6d4)] == b'6CGnome'
import struct
assert struct.unpack_from('<I',b,0xc2a768+0x638)[0] == 0x52a060
expect(0x52a060,'55b81b00000089e55dc3')
root = Path(__file__).resolve().parents[2]
ids = (root / 'game/shared/terror/TerrorWeaponIDs.h').read_text()
carried = (root / 'game/shared/terror/weapons/l4d_carryable_items.h').read_text()
assert 'TERROR_WEAPON_GNOME = 27,' in ids
assert 'return TERROR_WEAPON_GNOME;' in carried.split('class CGnome : public CCarriedProp',1)[1]
challenge = (root / 'game/server/terror/Director/DirectorChallengeMode.cpp').read_text()
lookup = challenge.split('CBaseEntity *CDirectorChallengeMode::FindRescueTrigger()',1)[1].split('bool CDirectorChallengeMode::ShouldAllowEntireTeamTouch',1)[0]
assert 'TheTerrorNavMesh->GetRescueVehicleArea()' in lookup
assert 'trigger->GetAbsOrigin().z <= center.z' in lookup
assert 'center.z <= maxs.z' not in lookup
assert 'm_hRescueTrigger = trigger;' in lookup
gate = challenge.split('bool CDirectorChallengeMode::ShouldAllowEntireTeamTouch',1)[1].split('\n}',1)[0]
assert 'trigger != m_hRescueTrigger.Get()' in gate
assert '!HasChallengeScript()' in gate
mode_header = (root / 'game/server/terror/Director/DirectorChallengeMode.h').read_text()
assert 'return m_hScript && ( m_bScriptActive || m_bScriptModeAvailable );' in mode_header
legacy = challenge.split('void CDirectorChallengeMode::BeginScript',1)[1].split('void CDirectorChallengeMode::EndScript',1)[0]
assert 'm_bScriptActive = true;' in legacy
assert 'm_bScriptModeAvailable = true;' not in legacy
for scope, active, available, expected in ((False,False,False,False),
                                         (False,True,True,False),
                                         (True,False,False,False),
                                         (True,True,False,True),
                                         (True,False,True,True),
                                         (True,True,True,True)):
    assert bool(scope and (active or available)) == expected
assert '"cm_VIPTarget"' in gate and '"cm_HealingGnome"' in gate
assert 'player->GetActiveTerrorWeapon()' in gate and 'TERROR_WEAPON_GNOME' in gate
assert 'GetTouchingEntities()' in gate
triggers = (root / 'game/server/triggers.cpp').read_bytes().decode('latin1')
assert 'GetChallengeMode()->ShouldAllowEntireTeamTouch( this )' in triggers
expect(0x88a96f,'83f81b')
assert 'GetScriptValue( "cm_FirstManOut", 0 )' in challenge
assert 'rescue->TransferEntireTeamStartTouchToStartTouch();' in challenge
transfer = triggers.split('void CTriggerMultiple::TransferEntireTeamStartTouchToStartTouch()',1)[1].split('void CTriggerMultiple::TeamTouchThink',1)[0]
assert 'm_OnEntireTeamStartTouch.GetFirstAction()' in transfer
assert transfer.index('m_OnEntireTeamStartTouch.RemoveEventAction( action )') < transfer.index('m_OnStartTouch.AddEventAction( action )')
assert 'new CEventAction' not in transfer
assert b[0xcd2878:b.index(b'\0',0xcd2878)] == b'cm_FirstManOut'
expect(0xb07dc7,'e88440b2ff')
expect(0xb07dd3,'e85840b2ff')
vscript = (root / 'game/server/vscript_server.cpp').read_bytes().decode('latin1')
assert 'TerrorFindRescueAreaTrigger, "FindRescueAreaTrigger"' in vscript
wrapper = vscript.split('HSCRIPT TerrorFindRescueAreaTrigger()',1)[1].split('void ParseEntitySpawnTable',1)[0]
assert 'mode ? mode->FindRescueTrigger() : NULL' in wrapper
assert 'return ToHScript(' in wrapper
assert b[0xd3d9a1:b.index(b'\0',0xd3d9a1)] == b'FindRescueAreaTrigger'
expect(0xb32f14,'e82763d5ff')
expect(0xb32f20,'e8abb4acff')
expect(0xb41ae7,'c70568e70201002fb300')
search = (root / 'game/server/nav_pathfind.h').read_bytes().decode('latin1')
search = search.split('void SearchSurroundingAreas( CNavArea *startArea, const Vector &startPos',1)[1].split('class ISearchSurroundingAreasFunctor',1)[0]
assert '!( options & EXCLUDE_ELEVATORS )' in search
assert 'area->GetAttributes() & NAV_MESH_HAS_ELEVATOR' in search
assert 'const NavConnectVector &elevatorAreas = area->GetElevatorAreas();' in search
assert 'AddAreaToOpenList( elevatorAreas[elevatorIndex].area, area, startPos, maxRange )' in search
assert search.index('check down ladders') < search.index('const NavConnectVector &elevatorAreas')
nav = (root / 'game/server/terror/terror_nav_mesh.cpp').read_bytes().decode('latin1')
selector = nav.split('void TerrorNavMesh::ComputeRescueVehicleArea()',1)[1].split('void TerrorNavMesh::ComputeDirectedFlowDistances',1)[0]
assert 'SPAWN_RESCUE_VEHICLE' in selector
assert 'int bestDepth = -1;' in selector and 'score.depth > bestDepth' in selector
assert 'INCLUDE_INCOMING_CONNECTIONS | INCLUDE_BLOCKED_AREAS, TEAM_ANY' in selector
assert 'SearchSurroundingAreas( area, area->GetCenter(), score, -1.0f,' in selector
depth = nav.split('struct RescueVehicleDepth',1)[1].split('void TerrorNavMesh::ComputeRescueVehicleArea',1)[0]
assert 'parent && steps < 16' in depth and 'parent = parent->GetParent()' in depth
assert 'depth = MAX( depth, steps );' in depth
assert 'ComputeDirectedFlowDistances();\r\n\tComputeRescueVehicleArea();' in nav or 'ComputeDirectedFlowDistances();\n\tComputeRescueVehicleArea();' in nav
assert 'if ( m_rescueVehicleArea == area )' in nav
expect(0x97c45d, 'f6872d01000080')
expect(0x97c470, '8b527883f80f7f04')
expect(0x97c47c, '8b4d1039017d028901')
# Independent parent-chain boundary cases: depth counts edges, capped at 16.
for edges, expected in ((0,0),(1,1),(15,15),(16,16),(17,16),(100,16)):
    steps, remaining = 0, edges
    while remaining and steps < 16:
        steps += 1
        remaining -= 1
    assert steps == expected
print('PASS: rescue selector, trigger lookup, native gnome ID and mutation output-gate inspection. Full lifecycle/runtime parity remains unverified; no build.')
