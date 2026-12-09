"""Original point_prop_use_target output contexts; no build/game/script VM."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
BINARY = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
source = (ROOT / 'game/server/terror/terror_finale_entities.cpp').read_bytes().decode('latin1').replace('\r\n', '\n')
target = source.split('class CPropUseTarget :', 1)[1].split('bool TryUseCarriedPropTarget', 1)[0]

# Original typedescription records declare void event outputs, each owned by
# CPointPropUseTarget. Check actual record offsets/member offsets and emitted
# instructions, so changing local names cannot manufacture the native contract.
for record, displacement, external, member, start in (
    (0xf0e280, 0x450, 'OnUseStarted', 'm_started', 0x520929),
    (0xf0e2c0, 0x468, 'OnUseCancelled', 'm_cancelled', 0x5207fa),
    (0xf0e300, 0x480, 'OnUseFinished', 'm_finished', 0x5208ba),
):
    typ, name, offset, flags, key = struct.unpack_from('<5I', BINARY, record)
    assert typ == 11 and flags >> 16 & 0x10 and offset == displacement
    assert BINARY[key:BINARY.index(b'\0', key)].decode() == external
    # Same target register goes to caller and activator; event object is this
    # plus the output offset, delay0. All three call the same native FireOutput.
    assert BINARY[start:start + 8] == bytes.fromhex('895c2408895c2404')
    assert BINARY[start + 8:start + 10] == bytes.fromhex('81c3')
    assert struct.unpack_from('<I', BINARY, start + 10)[0] == displacement
    assert BINARY[start + 14:start + 26] == bytes.fromhex('891c24c744240c00000000e8')
    assert start + 30 + struct.unpack_from('<i', BINARY, start + 26)[0] == 0x62df10
    assert f'DEFINE_OUTPUT( {member}, "{external}" )' in target
    assert f'{member}.FireOutput( this, this );' in target
    assert f'{member}.FireOutput( player, this )' not in target

start = target.split('bool Start( CTerrorPlayer *player )', 1)[1].split('void Use(', 1)[0]
assert start.index('if ( !CanUse( player, true ) )') < start.index('m_started.FireOutput')
assert start.index('GetEntityIAmPerformingActionOn() != this') < start.index('m_started.FireOutput')
cancel = target.split('void Cancel()', 1)[1].split('void InputActivate', 1)[0]
assert cancel.index('m_player = NULL') < cancel.index('player->StopUseActions()') < cancel.index('m_cancelled.FireOutput')
finish = target.split('void UseThink()', 1)[1]
assert finish.index('gpGlobals->curtime < m_finish') < finish.index('m_finished.FireOutput')
assert finish.index('UTIL_Remove( item )') < finish.index('m_finished.FireOutput')
# Native weapon completion invokes the prop-use finish helper before the
# Director score notification; confirm the original calls, not just source.
def native_call(at, target):
    assert BINARY[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', BINARY, at + 1)[0] == target

native_call(0x529471, 0x5208e0)
native_call(0x52948a, 0x865540)
assert finish.index('m_finished.FireOutput') < finish.index('IncrementTeamScore( TEAM_SURVIVOR, player )')

# The native input uses the global Director transaction without a player.
assert struct.unpack_from('<I', BINARY, 0xf4ec60 + 24)[0] == 0x8655d0
info = (ROOT / 'game/server/terror/Director/info_director.cpp').read_text()
score_input = info.split('void CInfoDirector::InputIncrementTeamScore', 1)[1].split('\nvoid ', 1)[0]
assert 'TheDirector->IncrementTeamScore( nTeam )' in score_input
director = (ROOT / 'game/server/terror/Director.cpp').read_text()
score = director.split('void CDirector::IncrementTeamScore', 1)[1].split('\nvoid ', 1)[0]
assert score.index('IncrementScavengeTeamScore(') < score.index('NotifyTeamScored(') < score.index('OnTeamScoreIncremented(')
assert 'team > TEAM_SPECTATOR' in score
assert 'const bool competitive = rules->HasPlayerControlledZombies();' in score
assert 'competitive ? ( ( team == TEAM_ZOMBIE ? 1 : 0 ) ^' in score
assert '( rules->AreTeamsFlipped() ? 1 : 0 ) ) : 0' in score
mode = (ROOT / 'game/server/terror/Director/DirectorScavengeMode.cpp').read_text()
callback = mode.split('void CDirectorScavengeMode::OnTeamScoreIncremented', 1)[1].split('\nvoid ', 1)[0]
assert 'IncrementScavengeTeamScore(' not in callback
assert 'NotifyTeamScored(' not in callback
assert 'm_pScavengeMode->OnTeamScoreIncremented();' in score
assert 'scavenge_team_scored' not in callback
print('PASS: native record offsets and three original self/self FireOutput calls; start admission, cancellation reset and completion dispatch sites inspected. Full pouring behavior/runtime parity unverified.')
