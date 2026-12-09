"""Read-only chapter/final-handoff evidence; no compiler or game invocation."""
from pathlib import Path
import struct
import re

ROOT = Path(__file__).resolve().parents[2]
EXPORTS = Path('C:/ReverseEngineering/L4D2/Server')
binary = (EXPORTS / 'Binary/server.so').read_bytes()
native = (EXPORTS / 'Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')


def function(address):
    start = native.index('//===== FUN_' + address + ' @')
    end = native.find('//=====', start + 10)
    return native[start:end]


def target(address):
    assert binary[address] == 0xe8
    return address + 5 + struct.unpack_from('<i', binary, address + 1)[0]


# Native reason6: next mission chapter -> transition; no chapter -> PZEndGame.
assert target(0x873747) == 0x4f7090
assert binary[0x87374c:0x87375b] == bytes.fromhex('85c00f84060b0000c683e604000001')
assert target(0x87425d) == 0x866e50
lookup = function('00507090')
assert '"Game/chapter",iVar3 + 1' in lookup
assert '*DAT_0105c188 + 0x28' in lookup  # selected matchmaking session
assert struct.unpack_from('<f', binary, 0xbfa534)[0] == 4.0
assert binary[0x87377c:0x873784] == bytes.fromhex('f30f580534a5bf00')
# The transition preparation sends the original ShowStats message.
assert binary[0xc0014a:0xc00154] == b'ShowStats\0'
assert struct.unpack_from('<I', binary, 0x99bc6b)[0] == 0xc0014a

rules = (ROOT / 'game/shared/terror/TerrorGameRules.cpp').read_bytes().decode('latin1').replace('\r\n', '\n')
# StartScenarioExit constructs winner0, message"", time0 independently from
# its countdown. Native case5 then assigns the restart message, case6 keeps
# these defaults after preparing either PZEndGame or the chapter handoff.
assert binary[0x874377:0x87437e] == bytes.fromhex('c745ec00000000')
assert binary[0x874385:0x87438c] == bytes.fromhex('c745f400000000')
assert struct.unpack_from('<I', binary, 0x874381)[0] == 0xd44982
assert binary[0xd44982] == 0
assert binary[0x873840:0x873847] == bytes.fromhex('c74608bed4cc00')
assert binary[0xccd4be:0xccd4be + 22] == b'#L4D_Scenario_Restart\0'
event = rules.split('static void FireTerrorVersusRoundEnd(', 1)[1].split('void CTerrorGameRules::TerminateRound', 1)[0]
assert 'event->SetInt( "winner", 0 )' in event
assert 'event->SetInt( "reason", reason )' in event
assert '"#L4D_Scenario_Restart" : ""' in event
assert 'event->SetFloat( "time", 0.0f )' in event
assert 'GetWinningTeamNumber' not in event
terminate = rules.split('void CTerrorGameRules::TerminateRound(', 1)[1].split('static const char *FindNextTerrorVersusMap', 1)[0]
assert 'IsVersusMode() && reason == RESTART_VERSUS_SOMETHING1' in terminate
assert 'FireTerrorVersusRoundEnd( RESTART_VERSUS_SOMETHING1 )' in terminate
lookup = rules.split('static const char *FindNextTerrorVersusMap()', 1)[1].split('void CTerrorGameRules::RestartRound()', 1)[0]
assert 'session->GetSessionSettings()' in lookup
assert 'GetString( "game/campaign", "" )' in lookup
assert 'GetNumChapters( campaign, modeName )' in lookup
assert 'ResolveMapName( campaign, modeName, i + 1 )' in lookup
assert lookup.index('GetNumChapters') < lookup.index('GetMapInfoByBspName')
restart = rules.split('void CTerrorGameRules::RestartRound()', 1)[1].split('void CTerrorGameRules::', 1)[0]
advance_condition = 'IsVersusMode() && flip && m_bInSecondHalfOfRound && !finishVersusHalf'
handoff = restart.split('if ( ' + advance_condition + ' )', 1)[1].split('\n\tif ( flip )', 1)[0]
assert 'FindNextTerrorVersusMap()' in handoff
assert 'BeginTerrorCompetitiveEndGame();' in handoff
assert handoff.count('FireTerrorVersusRoundEnd( RESTART_VERSUS_ADVANCE )') == 2
assert handoff.index('BeginTerrorCompetitiveEndGame();') < handoff.index('FireTerrorVersusRoundEnd( RESTART_VERSUS_ADVANCE )')
assert handoff.rindex('SetTerrorRoundRestartTime(') < handoff.rindex('FireTerrorVersusRoundEnd( RESTART_VERSUS_ADVANCE )')
assert 's_versusCampaignScores[0] = m_iCampaignScore[0]' in handoff
assert 's_versusCampaignScores[1] = m_iCampaignScore[1]' in handoff
assert 's_versusTeamsFlipped = m_bAreTeamsFlipped' in handoff
assert handoff.index('s_versusNextMap = map') < handoff.index('next.SetValue( "" )')
assert 'gpGlobals->curtime + 4.0f' in handoff
assert 'player->ShowTransitionStats()' in handoff
think = rules.split('void CTerrorGameRules::Think()', 1)[1].split('// Update server player count', 1)[0]
assert 'if ( s_versusRestartPhase == TERROR_VERSUS_RESTART_MAP )\n\t\t\tCheckRestartRound();' in think
check = rules.split('void CTerrorGameRules::CheckRestartRound()', 1)[1].split('void CTerrorGameRules::CheckRoundTimeExpired()', 1)[0]
assert 'engine->ChangeLevel( s_versusNextMap.Get(), NULL )' in check
assert check.index('if ( IsVersusMode() )') < check.index('ConVarRef next')
assert 'Last campaign map keeps its results' not in restart
assert 'RESTART_VERSUS_ADVANCE = 6' in (ROOT / 'game/shared/terror/TerrorSharedDefs.h').read_text()
# Original first-half reason0: arm one second, assign restart message, notify
# players, toggle Director half before returning to the event writer.
assert struct.unpack_from('<f', binary, 0xbeb0ac)[0] == 1.0
assert binary[0x87398e:0x873996] == bytes.fromhex('f30f1005acb0be00')
assert binary[0x8739db:0x8739e2] == bytes.fromhex('c74608bed4cc00')
assert binary[0x873a07:0x873a0e] == bytes.fromhex('c683e504000001')
half_condition = 'IsVersusMode() && flip && !m_bInSecondHalfOfRound'
half = restart.split('if ( ' + half_condition + ' )', 1)[1].split('if ( ' + advance_condition, 1)[0]
assert 's_versusRestartPhase = TERROR_VERSUS_RESTART_HALF' in half
assert 'SetTerrorRoundRestartTime( gpGlobals->curtime + 1.0f )' in half
assert half.index('m_bInSecondHalfOfRound = true') < half.index('FireTerrorVersusRoundEnd( RESTART_VERSUS_HALF )')
assert half.index('DiscardTransitionSaveData()') < half.index('m_bInSecondHalfOfRound = true')
assert 'CleanUpMap' not in half and 'ForceChangeTeam' not in half
assert 'reason == RESTART_VERSUS_HALF ||' in event
assert 'if ( !finishVersusHalf )\n\t\t\tm_bInSecondHalfOfRound = !m_bInSecondHalfOfRound;' in restart
# Evaluate the production branch predicates, including the otherwise dangerous
# half-prepared state that now has secondhalf=true but must not advance maps.
def branch(expression, *, second, finishing, complete=True, versus=True):
    assert re.fullmatch(r'[A-Za-z_()!& ]+', expression)
    expression = expression.replace('IsVersusMode()', str(versus))
    expression = expression.replace('m_bInSecondHalfOfRound', str(second))
    expression = expression.replace('finishVersusHalf', str(finishing)).replace('flip', str(complete))
    return eval(expression.replace('&&', ' and ').replace('!', ' not '), {'__builtins__': {}}, {})
assert branch(half_condition, second=False, finishing=False)
assert not branch(advance_condition, second=False, finishing=False)
assert not branch(half_condition, second=True, finishing=True)
assert not branch(advance_condition, second=True, finishing=True)
assert branch(advance_condition, second=True, finishing=False)
assert not branch(half_condition, second=False, finishing=False, versus=False)
assert 'RESTART_VERSUS_HALF = 0' in (ROOT / 'game/shared/terror/TerrorSharedDefs.h').read_text()
# The native preparation calls each player's restore-record removal helper.
assert target(0x8739e5) == 0x87df70
assert 'FUN_009aa300(piVar2)' in function('0088df70')
assert 'FUN_008feb70(DAT_0100f5c4,param_1)' in function('009aa300')
assert target(0x8eeac7) == 0x8ee970  # find this player's record
assert target(0x8eeb07) == 0x8efdc0  # unlink that record
player = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1')
discard = player.split('void CTerrorPlayer::DiscardTransitionSaveData()', 1)[1].split('void CTerrorPlayer::TransitionRestore()', 1)[0]
assert 'FindPlayerSaveData( this )' in discard
assert 'if ( s_playerSaveData[i] == data )' in discard
assert 's_playerSaveData[i] = NULL' in discard and 'data->deleteThis()' in discard
assert 'ClearPlayerSaveData()' not in discard and 'RemoveAllItems' not in discard
print('PASS: native chapter/final handoff, phase0 one-second preparation/half state and production branch decisions, phase5/6 event payload/order, scores/team continuity and four-second ShowStats transition. Runtime remains unverified.')
