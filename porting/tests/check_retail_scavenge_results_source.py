"""Check Scavenge result data against retail ELF and evaluate source decisions.

Read-only Python verification: no compiler, generated executable or game launch.
This cannot establish rendering, networking or complete game-mode parity.
"""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
EXPORTS = Path('C:/ReverseEngineering/L4D2')


def source(name):
    return (ROOT / name).read_bytes().decode('utf-8').replace('\r\n', '\n')


client = (EXPORTS / 'Client/Binary/client.so').read_bytes()
score = source('game/client/terror/TerrorClientScoreBoardDialog.cpp')
mode = source('game/server/terror/Director/DirectorScavengeMode.cpp')
rules = source('game/shared/terror/TerrorGameRules.cpp')
native = (EXPORTS / 'Server/Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')

# These initialized ELF data addresses are directly file-mapped. Compare every
# action and pause, rather than testing a second hand-written animation table.
tables = {
    's_scavengeMatch': (0xe48ac0, 4),
    's_scavengeMatchTie': (0xe48ae0, 8),
    's_scavengeRoundTie': (0xe48b20, 8),
    's_scavengeRound': (0xe48b60, 4),
    's_scavengeHalf': (0xe48b80, 4),
}
for name, (address, count) in tables.items():
    body = re.search(r'\b' + name + r'\[\]\s*=\s*\{(.*?)\};', score, re.S)[1]
    pairs = [(int(a), float(b.rstrip('f'))) for a, b in
             re.findall(r'\{\s*(\d+)\s*,\s*([\d.f]+)\s*\}', body)]
    assert len(pairs) == count, name
    encoded = b''.join(struct.pack('<if', action, delay) for action, delay in pairs)
    assert encoded == client[address:address + count * 8], name

defaults = {
    'survivor_score_effect_delay': '0.25',
    'round_time_effect_delay': '0.05',
    'round_time_effect_duration': '3.0',
    'round_sound_effect_interval': '0.1',
}
for suffix, default in defaults.items():
    assert f'"scavenge_scoreboard_{suffix}", "{default}", FCVAR_DEVELOPMENTONLY' in score
assert 'AddTickSignal( GetVPanel(), 20 )' in score
assert 'AddTickSignal( GetVPanel(), 250 )' in score
assert 'if ( now <= m_nextCount ) return;' in score
assert 'm_deadline = now + m_steps[m_step].delay;' in score
assert 'if ( now >= m_deadline ) NextStep();' in score
assert 'm_endTime != rules->GetRoundEndTime()' in score
assert 'rules->GetRoundEndTime() <= 0.0f' in score
assert '"resource/UI/ScavengeTieBreakerPanel.res", "TieBreakerPanel"' in score
assert 'rules->GetWinningTeamNumber( round )' in score
assert 'm_tieResultRevealed = true;' in score


def cpp_expression(text):
    """Translate the scalar C++ ternaries under test; never execute source code."""
    text = text.strip()
    if text.startswith('('):
        depth = 0
        for i, ch in enumerate(text):
            depth += (ch == '(') - (ch == ')')
            if depth == 0:
                if i == len(text) - 1:
                    return '(' + cpp_expression(text[1:-1]) + ')'
                break
    depth = 0
    question = -1
    nested = 0
    for i, ch in enumerate(text):
        depth += (ch == '(') - (ch == ')')
        if depth:
            continue
        if ch == '?':
            if question < 0:
                question = i
            else:
                nested += 1
        elif ch == ':' and question >= 0:
            if nested:
                nested -= 1
            else:
                return ('(' + cpp_expression(text[question + 1:i]) + ' if ' +
                        cpp_expression(text[:question]) + ' else ' + cpp_expression(text[i + 1:]) + ')')
    assert question < 0, text
    return text


# Evaluate the actual scalar decision expressions extracted from production
# source. Expected cases come from retail FUN_008b3dd0, not from the port's tests.
end = mode.split('void CDirectorScavengeMode::OnRoundEnd()', 1)[1].split('\nvoid ', 1)[0]
primary = cpp_expression(re.search(r'int winner = (.*?);', end)[1])
tie = cpp_expression(re.search(r'if \( ta != tb \) winner = (.*?);', end)[1])
for a, b, ta, tb, expected in [
    (0, 0, 20, 40, 1), (0, 0, 90, 90, -1),
    (3, 3, 20, 40, 0), (3, 3, 40, 20, 1), (3, 3, 20, 20, -1),
    (3, 2, 100, 20, 0), (2, 3, 20, 100, 1),
]:
    env = dict(a=a, b=b, ta=ta, tb=tb)
    winner = eval(primary, {'__builtins__': {}}, env)
    if a == b and ta != tb:
        winner = eval(tie, {'__builtins__': {}}, env)
    assert winner == expected, (env, winner, expected)

assert 'FUN_00508500(DAT_00f7bdc8,1);' in native
assert 'FUN_00508500(DAT_00f7bdc8,2);' in native
assert 'IncrementScavengeMatchScore( 0 );' in end and 'IncrementScavengeMatchScore( 1 );' in end
assert 'SetWinningTeamNumber( winner + 1 )' in end
assert 'a == 0 ? ( ta > tb ? 0 : 1 ) : ( ta < tb ? 0 : 1 )' in end
assert 'm_nGasCansCollected > 0 ? m_flLastScoreTime' in end
assert 'GetRoundDuration( TEAM_SURVIVOR )' in end
assert 'GetRemainingAccumulatedTime() <= 0.0f' in end
scored = mode.split('void CDirectorScavengeMode::OnTeamScoreIncremented', 1)[1].split('void CDirectorScavengeMode::OnRoundEnd', 1)[0]
assert 'm_flLastScoreTime =' in scored and 'm_flTeamRoundTime.Set' not in scored
server = (EXPORTS / 'Server/Binary/server.so').read_bytes()
assert server[0x8a3e82:0x8a3e87] == bytes.fromhex('f30f104304')
assert server[0x8a40e8:0x8a40f2] == bytes.fromhex('807b0c000f85dffdffff')
assert 'm_iWinningTeamNumber.Set( IsScavengeMode() ? clamp( (int)m_nRoundNumber, 0, 4 ) : 0, iTeam )' in rules
assert rules.count('int CTerrorGameRules::GetWinningTeamNumber( int round ) const') == 2
restart = rules.split('// A tied pair is replayed.', 1)
assert len(restart) == 1
assert 'event->SetInt( "winners", a == b ? 0 : a > b ? 1 : 2 )' in mode
assert 'gameeventmanager->CreateEvent( name, matchFinished )' in mode
assert 'scavenge_score_tied' not in end

print('Passed five retail animation tables, native ConVar defaults/flags, strict counters, snapshot identity, seven source scoring decisions, tie awards, winner history and event payload. No build or runtime validation performed.')
