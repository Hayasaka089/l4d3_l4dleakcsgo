"""Competitive end-game protocol, native vote decisions and production wiring.

Read-only Python. Does not compile C++, execute game scripts, launch or deploy.
"""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]


def read(path):
    raw = (ROOT / path).read_bytes()
    try:
        return raw.decode('utf-8').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return raw.decode('cp1252').replace('\r\n', '\n')


binary = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text()
entity = read('game/server/terror/terror_finale_entities.cpp')
rules = read('game/shared/terror/TerrorGameRules.cpp')
player = read('game/server/terror/TerrorPlayer.cpp')
hud = read('game/client/terror/hud/VoteHud.cpp')
messages = read('game/shared/terror/terror_usermessages.cpp')

# Actual original descriptor's input function and the Director's match-end arm.
assert struct.unpack_from('<I', binary, 0xf21e98)[0] == 0x677340
assert struct.unpack_from('<I', binary, 13442340 + 7 * 4)[0] == 0x878290
assert '"PZEndGame",0,0,local_20,0' in native
# Original constructor immediates: flags0, period12, post-period5.
assert binary[0x38db0e:0x38db16] == bytes.fromhex('c744240c00000000')
assert struct.unpack_from('<I', binary, 0x38db1a)[0] == 0xd0663c
assert binary[0xd0663c:0xd0663f] == b'12\0'
assert binary[0xc409f5:0xc409f7] == b'5\0'
assert '"sv_pz_endgame_vote_period", "12", FCVAR_NONE' in entity
assert '"sv_pz_endgame_vote_post_period", "5", FCVAR_NONE' in entity
# Native aggregation compares NO>=YES (jge) at676faf and final decision6776b6.
assert binary[0x676faf:0x676fb2] == bytes.fromhex('394710')
assert binary[0x6776b6:0x6776b9] == bytes.fromhex('3945b0')

for name, size in [('PZEndGamePanelMsg', 1), ('PZEndGamePanelVoteRegisteredMsg', 1),
                   ('PZEndGameVoteStatsMsg', 8)]:
    assert f'usermessages->Register( "{name}", {size} )' in messages
    assert f'TERROR_DECLARE_HUD_MESSAGE( CPZEndGamePanel, {name} )' in hud
    assert f'TERROR_HOOK_HUD_MESSAGE( CPZEndGamePanel, {name} )' in hud
send = entity.split('void SendPZStats(', 1)[1].split('\n\t}', 1)[0]
assert re.findall(r'WRITE_BYTE\( stats\.(\w+)\[team\] \)', send) == ['potential', 'yes', 'no', 'finished']
assert 'int m_stats[2][4]' in hud
assert '"resource/UI/PZEndGamePanel.res"' in hud
assert 'm_pzVoters[index].Get() == player && m_pzVotes[index]' in entity
assert 'm_pzVoters[i].Get() != player' in entity
assert 'Q_memcpy( &stats, m_pzFinalStats, sizeof( stats ) )' in entity
assert 'PZMessage( true, player )' in entity and 'SendPZStats( stats, player )' in entity
assert 'DEFINE_INPUTFUNC( FIELD_VOID, "PZEndGame", InputPZEndGame )' in entity
assert 'NotifyOuttroPZVote( this, !Q_stricmp( cmd, "PZEndGameYes" ) )' in player
assert 'BeginTerrorCompetitiveEndGame();' in rules
assert 'MAX_PLAYERS_ARRAY_SAFE' not in entity  # Client-resource-only macro.
assert 'EHANDLE m_pzVoters[MAX_PLAYERS + 1]' in entity
assert 'unsigned char m_pzVotes[MAX_PLAYERS + 1]' in entity
assert 'DEFINE_AUTO_ARRAY( m_pzVoters, FIELD_EHANDLE )' in entity
assert 'DEFINE_AUTO_ARRAY( m_pzVotes, FIELD_CHARACTER )' in entity
assert 'DEFINE_EMBEDDED( m_pzPeriod )' not in entity
assert 'DEFINE_FIELD( m_pzVoteDeadline, FIELD_TIME )' in entity
assert 'DEFINE_FIELD( m_pzPostDeadline, FIELD_TIME )' in entity
# Preserve this SDK timer's strict expiry comparison without requiring a
# non-existent CountdownTimer::m_DataMap specialization.
assert 'return (Now() > m_timestamp);' in read('game/shared/util_shared.h')
assert 'return gpGlobals->curtime > m_pzVoteDeadline;' in entity
assert 'engine->ChangeLevel( map, NULL )' in entity
assert 'else if ( TheDirector ) TheDirector->FinishScenarioExit();' in entity
assert 'TerrorVoteKeyInput( down, keynum, binding )' in read('game/client/terror/TerrorClientMode.cpp')

# Evaluate scalar decision expressions extracted from production, not a second
# manually maintained C++ implementation. Expected cases come from native arms.
finished = re.search(r'stats\.finished\[team\] = (.*?);', entity, re.S)[1]
rejection = re.search(r'if \( (.*?) \)\n\s*earlyRejection = true;', entity, re.S)[1]
rejection = rejection[rejection.rfind('!HasPZVoteExpired()'):]
failed = re.search(r'if \( (stats\.potential\[team\].*?) \) m_pzResult = 2;', entity)[1]


def evaluate(expression, stats, team, expired):
    expression = expression.replace('HasPZVoteExpired()', 'expired')
    expression = expression.replace('&&', ' and ').replace('||', ' or ')
    expression = re.sub(r'!(?!=)', ' not ', expression)
    expression = re.sub(r'stats\.(\w+)\[team\]', r'stats["\1"][team]', expression)
    return bool(eval(' '.join(expression.split()), {'__builtins__': {}},
                     dict(stats=stats, team=team, expired=expired)))


def result(potential, yes, no, expired):
    stats = dict(potential=potential, yes=yes, no=no, finished=[False, False])
    for team in range(2):
        stats['finished'][team] = evaluate(finished, stats, team, expired)
    if any(evaluate(rejection, stats, team, expired) for team in range(2)):
        stats['finished'] = [True, True]
    if not all(stats['finished']):
        return 0
    return 2 if any(evaluate(failed, stats, team, expired) for team in range(2)) else 1


cases = [
    (([4, 4], [0, 0], [0, 0], False), 0),
    (([4, 4], [4, 0], [0, 0], False), 0),
    (([4, 4], [4, 4], [0, 0], False), 1),
    (([4, 4], [2, 0], [2, 0], False), 2),
    (([4, 4], [3, 3], [1, 0], True), 1),
    (([4, 4], [0, 4], [0, 0], True), 2),
    (([4, 4], [4, 1], [0, 3], True), 2),
    (([0, 4], [0, 0], [0, 0], False), 2),
    (([0, 0], [0, 0], [0, 0], False), 1),
]
for arguments, expected in cases:
    assert result(*arguments) == expected, arguments
mode = read('game/server/terror/Director/DirectorScavengeMode.cpp')
assert 'FL_FROZEN | FL_GODMODE | FL_UNBLOCKABLE_BY_PLAYER' in mode
spawn = read('game/server/player.cpp').split('void CBasePlayer::Spawn(', 1)[1]
assert 'ClearFlags();' in spawn
print('Passed native end-game input/defaults/reason arm, three message payloads, nine team-vote cases, one-ballot/slot identity, late-result snapshot, HUD/input wiring and score freeze/reset. No build or runtime proof.')
