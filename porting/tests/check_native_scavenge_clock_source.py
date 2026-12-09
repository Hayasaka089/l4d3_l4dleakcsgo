"""Read-only original binary/decomp and source contracts; no build or VM."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path('C:/ReverseEngineering/L4D2')
b = (NATIVE / 'Server/Binary/server.so').read_bytes()
n = (NATIVE / 'Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')
c = (NATIVE / 'Client/Exports/client.so_ALL_decompiled.cpp').read_text(errors='replace')


def function(text, address):
    start = text.index('//===== FUN_' + address + ' @')
    return text[start:text.index('//=====', start + 10)]


def source(path):
    return (ROOT / path).read_bytes().decode('latin1').replace('\r\n', '\n')


duration = function(n, '005074a0')
assert 'param_1 + 0x448' in duration and 'param_1 + 0x444' in duration
assert 'fVar1 = fVar1 - *(float *)(param_1 + 0x444)' in duration
remaining = function(n, '00507770')
assert 'FUN_005074a0(param_1)' in remaining
assert '*(float *)(param_1 + 0x44c) - (float)lVar1' in remaining
# Ghidra incorrectly marks NetworkStateChanged noreturn. The actual machine
# code continues to write zero / the signed sum into the same network field.
assert b[0x4f77b1:0x4f77b4] == bytes.fromhex('0f57c0')
assert b[0x4f77d5:0x4f77dd] == bytes.fromhex('f30f11834c040000')
assert b[0x4f7807:0x4f780b] == bytes.fromhex('f30f58c8')
assert b[0x4f781f:0x4f7827] == bytes.fromhex('f30f118b4c040000')
# The active survivor-team GetRoundDuration branch used by overtime scoring
# delegates to CalculateRoundDuration, rather than a recorded half duration.
team_duration = function(n, '005074f0')
assert 'param_2 == 2' in team_duration and 'FUN_005074a0()' in team_duration
assert 'FUN_005039d0()' in team_duration and 'param_1 + 0x470 + iVar2 * 4' in team_duration
# Real SetRoundEndTime writes the raw end-start into the logical team's slot,
# then updates the best time. These writes survive Ghidra's noreturn error.
assert b[0x4f75a7:0x4f75af] == bytes.fromhex('f30f5c8344040000')
assert b[0x4f75e2:0x4f75eb] == bytes.fromhex('f30f1184b370040000')
assert b[0x4f760b:0x4f760f] == bytes.fromhex('f30f5fc1')
assert b[0x4f7623:0x4f762b] == bytes.fromhex('f30f11836c040000')
name = struct.unpack_from('<I', b, 0x4fb735)[0]
assert b[name:b.index(0, name)] == b'm_flTeamBestRoundTime'
assert 'playercontrolledzombies' in function(n, '00506790')
assert 'return 2 - (uint)(cVar1' in function(n, '005039d0')
score = function(n, '008b2fa0')
assert '"ScavengeScoreBonusTime"' in score
assert score.index('FUN_005077b0') < score.index('FUN_005074f0') < score.index('FUN_005077f0')
reset = function(n, '008b2b10')
assert reset.index('FUN_005077b0') < reset.index('"ScavengeRoundInitialTime"') < reset.index('FUN_005077f0')

announce = function(n, '008b5400')
assert 'piVar2[0x7db] != 2' in announce
assert '"Scavenge.ClusterSpawned"' in announce and '+ DAT_00bfb0ac' in announce
assert struct.unpack_from('<f', b, 0xbeb0ac)[0] == 1.0
# This is connection state, not team 2: the leave helper writes 2 here.
disconnect = function(n, '0046e890')
assert '"game_playerleave"' in disconnect and 'piVar1[0x7db] = 2' in disconnect
advance = function(n, '008b4480')
assert advance.index('FUN_008b5400') < advance.index('"ScavengeClusterBonusTime"') < advance.index('FUN_005077f0')
# The actual client HUD consumes the equivalent replicated accumulated clock.
assert 'FUN_004f07d0(DAT_00f09780)' in function(c, '008450c0')
assert '*(float *)(param_1 + 0x118) - (float)lVar1' in function(c, '004f07d0')

rules = source('game/shared/terror/TerrorGameRules.cpp')
assert rules.count('return MAX( 0.0f, m_flAccumulatedTime - CalculateRoundDuration() );') == 2
assert rules.count('if ( m_flRoundStartTime != 0.0f && end == 0.0f )') == 2
assert rules.count('return MAX( 0.0f, end - m_flRoundStartTime );') == 2
assert rules.count('return m_flRoundStartTime != 0.0f && m_flRoundEndTime == 0.0f;') == 2
assert rules.count('return m_flRoundDuration[GetVersusTeamFor( team ) - 1];') == 2
assert rules.count('if ( team == TEAM_SURVIVOR && m_flRoundStartTime != 0.0f && m_flRoundEndTime == 0.0f )') == 2
assert 'm_flRoundDuration.Set( m_bInSecondHalfOfRound ? 1 : 0' not in rules
setter = rules.split('void CTerrorGameRules::SetRoundEndTime( float flTime )', 1)[1].split('\n}', 1)[0]
assert setter.index('m_flRoundEndTime = flTime') < setter.index('m_flRoundDuration.Set(') < setter.index('m_flTeamBestRoundTime = MAX(')
assert 'GetVersusTeamFor( TEAM_SURVIVOR ) - 1, m_flRoundEndTime - m_flRoundStartTime' in setter
override = rules.split('void CTerrorGameRules::OverrideRoundDuration(', 1)[1].split('\n}', 1)[0]
assert 'GetVersusTeamFor( team ) - 1, flTime' in override
terminate = rules.split('void CTerrorGameRules::TerminateRound(', 1)[1].split('\n}', 1)[0]
assert 'SetRoundEndTime( gpGlobals->curtime )' in terminate
for field in ('m_flRoundStartTime', 'm_flRoundEndTime', 'm_flAccumulatedTime'):
    assert 'RecvPropFloat( RECVINFO( ' + field + ' ) )' in rules
    assert 'SendPropFloat( SENDINFO( ' + field + ' ) )' in rules
clear = rules.split('void CTerrorGameRules::ClearAccumulatedTime()', 1)[1].split('\n}', 1)[0]
assert 'm_flAccumulatedTime = 0.0f' in clear and 'ScavengeTimeRemaining' not in clear

s = source('game/server/terror/Director/DirectorScavengeMode.cpp')
h = source('game/server/terror/Director/DirectorScavengeMode.h')
assert 'm_RoundTimer' not in s + h
start = s.split('void CDirectorScavengeMode::OnGameplayStart()', 1)[1].split('\n}', 1)[0]
assert 'SetRoundStartTime( gpGlobals->curtime )' in start
# The native round-start handler adds the script-configured time to the
# accumulated clock before starting music and sending the map notification.
assert b[0x8a38f4:0x8a38f9] == bytes.fromhex('e8f73ec5ff')
assert start.index('SetRoundStartTime(') < start.index('AccumulateTime( GetScavengeRoundInitialTime() )')
assert start.index('AccumulateTime(') < start.index('PlayScavengeMusic(') < start.index('NotifyScavengeDirector(')
items = s.split('void CDirectorScavengeMode::InitializeItems()', 1)[1].split('\n}', 1)[0]
assert 'AccumulateTime(' not in items
assert 'GetRemainingAccumulatedTime() <= 0.0f' in s
assert '"ScavengeRoundInitialTime", scavenge_round_initial_time.GetFloat()' in s
assert '"ScavengeScoreBonusTime", scavenge_score_bonus_time.GetFloat()' in s
assert 'GetRoundDuration( TEAM_SURVIVOR ) + bonus' in s
# Overtime is a distinct absolute deadline, never a replacement round clock.
assert b[0x8a3584:0x8a358a] == bytes.fromhex('0f2f43247322')
# The held-can scan rejects invalid edicts, non-players and disconnected clients
# before its live survivor and active-weapon checks.
assert b[0x8a4d83:0x8a4d9a] == bytes.fromhex('8b403085c074de8b158c3dfd002b4258c1f80485c0759e')
assert b[0x8a4d3d:0x8a4d50] == bytes.fromhex('ff906c01000084c0742183be6c1f0000027418')
assert b[0x8a4eaf:0x8a4ed6] == bytes.fromhex(
    'ff902c01000084c00f84abfeffff893424e89b4ad5ff83f8020f859afeffff893424e80ad9c3ff'
)
assert b[0x8a4ee3:0x8a4eec] == bytes.fromhex('ff923806000083f810')
assert 'CountdownTimer m_OvertimeTimer;' in h
assert 'm_flOvertimeTime' not in s + h
update = s.split('void CDirectorScavengeMode::Update()', 1)[1].split('\nvoid ', 1)[0]
assert 'gpGlobals->frametime' not in update
assert 'm_OvertimeTimer.Start( scavenge_overtime_grace_time.GetFloat() )' in update
assert update.index('m_OvertimeTimer.GetRemainingTime() <= 0.0f') < update.index('OnOvertimeCancel()')
held = s.split('bool CDirectorScavengeMode::HasCarriedCan() const', 1)[1].split('\nvoid ', 1)[0]
assert 'ToTerrorPlayer( UTIL_PlayerByIndex( i ) )' in held
assert 'player->IsConnected()' in held and 'player->IsAlive()' in held
assert 'weapon->GetWeaponID() == TERROR_WEAPON_GASCAN' in held
assert all(extra not in held for extra in ('IsIncapacitated()', 'IsHangingFromLedge()', 'IsDominatedBySpecialInfected()'))
clock = s.split('float CDirectorScavengeMode::GetRoundTimeRemaining() const', 1)[1].split('\nvoid ', 1)[0]
assert 'GetRemainingAccumulatedTime()' in clock and 'm_OvertimeTimer' not in clock
scored = s.split('void CDirectorScavengeMode::OnTeamScoreIncremented', 1)[1].split('\nvoid ', 1)[0]
assert 'OnOvertimeCancel()' not in scored
# The retail score callback compares both halves and publishes only the tie event.
assert b[0x8a30ac:0x8a30b4] == bytes.fromhex('39c30f85fcfeffff')
assert b[0xcd561c:0xcd5630] == b'scavenge_score_tied\0'
assert b'scavenge_team_scored' not in b
assert 'scavenge_team_scored' not in scored
assert 'FireScavengeEvent( "scavenge_score_tied" )' in scored
# Retail decrements objectives in the score callback, then checks the
# remaining count and the second-half lead during scenario update.
assert b[0x8a2fc6:0x8a2fcf] == bytes.fromhex('8b82a003000083e801')
assert b[0x8a372f:0x8a3737] == bytes.fromhex('8b8aa003000085c9')
assert b[0x8a374c:0x8a3750] == bytes.fromhex('39c77f46')
assert 'OnRoundEnd()' not in scored
assert update.index('OnOvertimeCancel()') < update.index('GetScavengeItemsRemaining() <= 0')
assert update.index('GetScavengeItemsRemaining() <= 0') < update.index('IsInSecondHalfOfRound()')
assert 'player->EmitSound( "Scavenge.ClusterSpawned", gpGlobals->curtime + 1.0f )' in s
cluster = s.split('void CDirectorScavengeMode::OnItemRemovedFromCluster(', 1)[1].split('void CDirectorScavengeMode::OnGasCanCollected', 1)[0]
assert 'IsConnected()' in cluster and 'GetTeamNumber' not in cluster
assert cluster.index('"Scavenge.ClusterSpawned"') < cluster.index('AccumulateTime( bonus )')
assert 'm_bRoundActive' not in cluster  # bonuses also count before the round starts
end = s.split('void CDirectorScavengeMode::OnRoundEnd()', 1)[1].split('void CDirectorScavengeMode::OnScavengeItemSpawned', 1)[0]
# Overtime start sets a live flag and a separate per-half history flag.
# Ending overtime clears the live flag; results still test the history flag.
assert b[0x8a32f9:0x8a3301] == bytes.fromhex('c6400b01c6400c01')
assert b[0x8a344a:0x8a344e] == bytes.fromhex('c6430b00')
assert b[0x8a40e8:0x8a40ec] == bytes.fromhex('807b0c00')
assert s.count('m_bHadOvertime = false;') == 1 and s.count('m_bHadOvertime = true;') == 1
assert 'GetRemainingAccumulatedTime() <= 0.0f' in end and '!m_bHadOvertime' in end
assert 'SetRoundEndTime(' not in end  # otherwise TerminateRound returns before scheduling
assert end.index('const float finalTime') < end.index('TerminateRound(') < end.index('ShowRoundScoreboard( true )')
hud = source('game/client/terror/hud/ScavengeTimerHud.cpp')
assert 'rules->GetRemainingAccumulatedTime()' in hud
assert 'GetScavengeTimeRemaining()' not in hud
print('PASS: native/client clock formula, scripted time budgets, overtime score recovery, connected-player delayed cluster notice, pre-start bonus preservation and restart ordering. No runtime parity claim.')
