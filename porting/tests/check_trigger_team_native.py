"""Partial team-trigger contract; full team enumeration remains unverified."""
from pathlib import Path

root = Path(__file__).resolve().parents[2]
source = (root / 'game/server/triggers.cpp').read_bytes().decode('latin1')
native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
touch = source.split('void CTriggerMultiple::MultiTouch', 1)[1].split('void CTriggerMultiple::ActivateMultiTrigger', 1)[0]
assert touch.index('PassesTriggerFilters') < touch.index('CheckEntireTeamTouch')
assert 'm_iEntireTeam && !m_bEntireTeamTouching && pOther &&' in touch
assert 'pOther->IsPlayer() && pOther->GetTeamNumber() == m_iEntireTeam' in touch
ordinary = touch.split('if ( !m_iEntireTeam )',1)[1].split('if ( m_iEntireTeam &&',1)[0]
assert '!m_bAllowIncap && pPlayer->IsIncapacitated()' in ordinary
assert '!m_bAllowGhost && pPlayer->IsGhost()' in ordinary
assert ordinary.count('EndTouch( pOther );') == 2
assert touch.index('EndTouch( pOther );') < touch.index('ActivateMultiTrigger( pOther )')
# Retail invokes virtual EndTouch for disallowed incap/ghost contacts and
# still falls through to the normal OnTrigger activation path.
assert native[0xb0e2d4:0xb0e2da] == bytes.fromhex('ff90b8010000')
assert native[0xb0e320:0xb0e326] == bytes.fromhex('ff90b8010000')
# Contact-only team start requires player identity and matching team before
# enumeration; a previously latched trigger skips the start path.
assert native[0xb0e27b:0xb0e282] == bytes.fromhex('80bb8405000000')
assert native[0xb0e34b:0xb0e351] == bytes.fromhex('3b8388050000')
assert native[0xb0e267:0xb0e26d] == bytes.fromhex('ff904c030000')
assert native[0xb0e26f:0xb0e271] == bytes.fromhex('7423')
team = source.split('void CTriggerMultiple::CheckEntireTeamTouch', 1)[1].split('#endif', 1)[0]
start = team.split('if ( allTouching && !m_bEntireTeamTouching && CountQualifyingTeamTotal() > 0 && CanFireEntireTeamStartTouch() )', 1)[1].split('else if', 1)[0]
end = team.split('else if ( !allTouching && m_bEntireTeamTouching )', 1)[1]
assert start.index('m_OnEntireTeamStartTouch.FireOutput') < start.index('m_bEntireTeamTouching = true')
assert end.index('m_OnEntireTeamEndTouch.FireOutput') < end.index('m_bEntireTeamTouching = false')
# Retail contact start, periodic start and periodic end all latch after output.
for address, expected in ((0xb0e3f8, 'c6838405000001'),
                          (0xb0e4ea, 'c6838405000001'),
                          (0xb0e528, 'c6838405000000')):
    assert native[address:address+7] == bytes.fromhex(expected)
spawn = source.split('void CTriggerMultiple::Spawn', 1)[1].split('void CTriggerMultiple::MultiTouch', 1)[0]
assert 'SetThink( &CTriggerMultiple::TeamTouchThink )' in spawn
assert 'gpGlobals->curtime + 10.0f + ( entindex() % 10 ) * 0.1f' in spawn
poll = source.split('void CTriggerMultiple::TeamTouchThink', 1)[1].split('void CTriggerMultiple::StartTouch', 1)[0]
assert 'SetNextThink( gpGlobals->curtime + 1.0f )' in poll
assert 'CheckEntireTeamTouch( NULL )' in poll
assert 'DEFINE_THINKFUNC( TeamTouchThink )' in source
# Spawn installs the retail periodic callback in the ordinary think slot.
assert native[0xb0ef2c:0xb0ef34] == bytes.fromhex('c744240810e4b000')
assert native[0xb0e4da:0xb0e4e2] == bytes.fromhex('c744240400000000')
assert native[0xb0e518:0xb0e520] == bytes.fromhex('c744240400000000')
aggregate = source.split('bool CTriggerMultiple::AreAllTeamPlayersTouching',1)[1].split('void CTriggerMultiple::CheckEntireTeamTouch',1)[0]
assert 'pTeam && pTeam->GetNumPlayers() == 0' in aggregate
assert 'i = 1; i <= gpGlobals->maxClients; ++i' in aggregate
assert 'IsPlayerQualifyingForTeam( pPlayer ) && m_hTouchingEntities.Find( pPlayer ) == -1' in aggregate
assert aggregate.index('return false;', aggregate.index('m_hTouchingEntities.Find')) < aggregate.index('return true;')
assert '!m_bDisabled' not in aggregate and '!m_bDisabled' not in team
# Native CTeam RTTI/vtable establishes that virtual +0x354 is its player
# vector count getter. A registered team with zero members seeds all=false.
import struct
assert struct.unpack_from('<I',native,0xcc6588+0x354)[0] == 0x829290
assert native[0x829297:0x82929d] == bytes.fromhex('8b8060040000')
assert native[0xb0e47e:0xb0e484] == bytes.fromhex('ff9254030000')
assert native[0xb0e538:0xb0e53c] == bytes.fromhex('c645ec00')
# Periodic enumeration starts with all=true. A latched all=true path skips
# the end output regardless of count; count>0 is required only for start.
assert native[0xb0e452:0xb0e456] == bytes.fromhex('c645ec01')
assert native[0xb0e500:0xb0e506] == bytes.fromhex('807dec0075f2')
assert native[0xb0e4a6:0xb0e4ad] == bytes.fromhex('8b45f485c07e4b')
for method, output, condition in (('StartTouch','Start','!wasAllTouching && allTouching && CanFireEntireTeamStartTouch()'),
                                  ('EndTouch','End','wasAllTouching && !allTouching')):
    contact = source.split(f'void CTriggerMultiple::{method}',1)[1].split('\n}\n',1)[0]
    # Ignore the base-only early return when checking the two snapshots.
    snapshots = contact.split('const bool wasAllTouching',1)[1]
    assert snapshots.index(f'BaseClass::{method}(pOther)') < snapshots.index('const bool allTouching')
    assert f'if ( {condition} )' in snapshots
    assert f'm_OnEntireTeam{output}Touch.FireOutput(pOther, this)' in snapshots
    assert 'pOther->GetTeamNumber() != m_iEntireTeam' in contact
# Retail wraps base StartTouch and EndTouch in two enumerations.
assert native[0xb10574:0xb10579] == bytes.fromhex('e837300000')
assert native[0xb10580:0xb10585] == bytes.fromhex('e83bfeffff')
assert native[0xb1058b:0xb10590] == bytes.fromhex('e820300000')
assert native[0xb0fc64:0xb0fc69] == bytes.fromhex('e847390000')
assert native[0xb0fc70:0xb0fc75] == bytes.fromhex('e8abfdffff')
assert native[0xb0fc7b:0xb0fc80] == bytes.fromhex('e830390000')
eligible = source.split('bool CTriggerMultiple::IsPlayerQualifyingForTeam',1)[1].split('int CTriggerMultiple::CountQualifyingTeamTotal',1)[0]
assert '!pPlayer->edict() || !pPlayer->IsConnected() || !pPlayer->IsAlive()' in eligible
player_header = (root / 'game/server/player.h').read_bytes().decode('latin1')
assert 'return m_iConnected != PlayerDisconnected;' in player_header
states = player_header.split('enum PlayerConnectedState',1)[1].split('};',1)[0]
assert states.index('PlayerConnected,') < states.index('PlayerDisconnecting,') < states.index('PlayerDisconnected,')
# Retail enumerator rejects disconnected state (2) before alive/team tests.
assert native[0xb1368f:0xb13696] == bytes.fromhex('83be6c1f000002')
assert native[0xb13696:0xb13698] == bytes.fromhex('7428')
# Native membership lookup returns false on index -1; enumeration clears
# all and exits on the first non-touching eligible player.
assert native[0xb0e1e9:0xb0e1ef] == bytes.fromhex('83f8ff0f95c0')
assert native[0xb13893:0xb13897] == bytes.fromhex('c6400400')
print('PASS: filter, latch, periodic/empty-team, contact transitions and disconnected-player contracts. Full parity remains pending; no build.')
