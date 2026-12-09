"""Retail/source decisions for Scavenge, Survival and Versus. No compiler or engine."""
from pathlib import Path
from itertools import product
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
RETAIL = Path('C:/ReverseEngineering/L4D2/Server')
binary = (RETAIL / 'Binary/server.so').read_bytes()
exports = (RETAIL / 'Exports/server.so_ALL_decompiled.cpp').read_text(errors='replace')


def native(address):
    start = exports.index('//===== FUN_' + address + ' @')
    return exports[start:exports.index('//=====', start + 10)]


def source(name):
    return (ROOT / 'game/server/terror/Director' / name).read_text(encoding='utf-8')


def method(text, name):
    return text.split(name, 1)[1].split('\n}', 1)[0]


def predicate(text, prefix):
    start = text.index(prefix) + len(prefix)
    depth = 1
    end = start
    while depth:
        depth += (text[end] == '(') - (text[end] == ')')
        end += 1
    return text[start:end - 1].strip()


def evaluate(expression, substitutions, values):
    for cxx, py in substitutions.items():
        expression = expression.replace(cxx, py)
    expression = expression.replace('&&', ' and ').replace('||', ' or ')
    expression = ' '.join(re.sub(r'!(?!=)', ' not ', expression).split())
    assert re.fullmatch(r'[\w\s()<>!=0-9]+', expression), expression
    return bool(eval(expression, {'__builtins__': {}}, values))


# The native objective guard tests the remaining count, then ORs both
# scores before the early termination call. A zero:zero empty roster is not
# in itself the end condition. The second-half comparison and latch follow.
assert binary[0x8a372f:0x8a3739] == bytes.fromhex('8b8aa003000085c97e57')
assert bytes.fromhex('89c109f974a3') in binary[0x8a3780:0x8a37b0]
assert bytes.fromhex('39c77f4685c0746c39c77568') in binary[0x8a3740:0x8a3770]
assert bytes.fromhex('c6430901') in binary[0x8a3740:0x8a3780]
assert struct.unpack_from('<I', binary, 0xceddc8 + 0x64)[0] == 0x8e45a0
assert bytes.fromhex('ff5064') in binary[0x8a4b40:0x8a4bd0]
assert binary[0xcedc18:0xcedc18+len(b'Event.ApproachingScavengeRoundWin\0')] == b'Event.ApproachingScavengeRoundWin\0'
assert 'FUN_008f0870(param_1,"all",0x3f800000,0)' in native('008f45a0')
assert '"Event.ApproachingScavengeRoundWin"' in native('008f45a0')
scavenge = source('DirectorScavengeMode.cpp')
update = method(scavenge, 'void CDirectorScavengeMode::Update()')
reset = method(scavenge, 'void CDirectorScavengeMode::Reset()')
assert 'm_bApproachingRoundWin = false;' in reset
assert 'else if ( !m_bApproachingRoundWin )' in update
assert update.index('OnOvertimeCancel()') < update.index('GetScavengeItemsRemaining() <= 0') < update.index('PlayScavengeMusic( "Event.ApproachingScavengeRoundWin" )')
assert update.index('m_bApproachingRoundWin = true;') < update.index('PlayScavengeMusic( "Event.ApproachingScavengeRoundWin" )')
end_expr = predicate(update[update.index('const int own ='):], 'if (')
clear_expr = predicate(update[update.index('if ( other == 0'):], 'if (')
end_subs = {'TerrorGameRules()->GetScavengeItemsRemaining()': 'remaining', 'TerrorGameRules()->IsInSecondHalfOfRound()': 'second'}
cases = 0
for remaining, own, other, second, latch in product((-1, 0, 1, 16), range(5), range(5), (False, True), (False, True)):
    env = dict(remaining=remaining, own=own, other=other, second=second, latch=latch)
    ended = evaluate(end_expr, end_subs, env)
    expected_end = (remaining <= 0 and bool(own or other)) or (second and own > other)
    assert ended == expected_end, env
    if second and not ended:
        cleared = evaluate(clear_expr, {}, env)
        assert cleared == (not other or own != other), env
        cue = not cleared and not latch
        assert cue == (own == other and other != 0 and not latch), env
    cases += 1

# Survival's original strict less-than compare is against the GameRules
# best field (the setter already performs max). Equal/new best is reason14.
assert bytes.fromhex('f30f1045f00f2f45f476b0') in binary[0x8af0c0:0x8af150]
assert bytes.fromhex('c744240410000000') in binary[0x8af0c0:0x8af150]
assert '"playercontrolledzombies"' in native('00506790')
assert '0x46c' in native('00507960')
assert binary[0xc1ab74:0xc1ab74+len(b'm_flTeamBestRoundTime\0')] == b'm_flTeamBestRoundTime\0'
assert '(float)lVar2 < (float)lVar3' in native('008bf0c0')
assert 'FUN_00884440(DAT_01000f08,0x10)' in native('008bf0c0')
survival = method(source('DirectorSurvivalMode.cpp'), 'void CDirectorSurvivalMode::EndSurvivalRound( void )')
assert survival.index('SetRoundEndTime( gpGlobals->curtime )') < survival.index('m_flLastRoundTime = TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR )')
assert 'm_flBestTime = TerrorGameRules()->GetTeamBestRoundTime()' in survival
assert 'm_flTeamBestRoundTime = m_flBestTime' not in survival
reason_prefix = 'if ( m_flRoundStartTime > 0.0f && TerrorGameRules() && TerrorGameRules()->HasPlayerControlledZombies()'
reason_expr = predicate(survival[survival.index(reason_prefix):], 'if (')
reason_subs = {'m_flRoundStartTime > 0.0f': 'clock_started', 'TerrorGameRules()->HasPlayerControlledZombies()': 'competitive', 'TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR )': 'duration', 'TerrorGameRules()->GetTeamBestRoundTime()': 'best', 'TerrorGameRules()': 'rules'}
for clock_start, rules, competitive, duration, previous_best in product((0, 100), (False, True), (False, True), (0, 1, 10, 600), (0, 1, 10, 600)):
    best = max(duration, previous_best)
    env = dict(clock_started=clock_start > 0, rules=rules, competitive=competitive, duration=duration, best=best)
    reason = 16 if evaluate(reason_expr, reason_subs, env) else 14
    assert reason == (16 if clock_start > 0 and rules and competitive and duration < best else 14), env
    cases += 1

# Versus: one full recipient pass for each original panel, not two messages
# per slot. Native iterator excludes disconnected players; the branch has
# no viewport for fake clients, so preserve the existing bot exclusion.
hide = native('008c4bd0')
assert hide.index('"fullscreen_vs_scoreboard"') < hide.index('FUN_0088cdf0(&local_2c)') < hide.index('"fullscreen_vs_results"') < hide.index('FUN_0088cdf0(&local_1c)')
assert 'piVar2[0x7db] != 2' in native('0088cdf0')
versus = method(source('DirectorVersusMode.cpp'), 'void CDirectorVersusMode::OnRoundStart( void )')
assert 'const char *panels[] = { "fullscreen_vs_scoreboard", "fullscreen_vs_results" };' in versus
assert versus.index('for ( int panel') < versus.index('for ( int i = 1') < versus.index('ShowViewPortPanel( panels[panel], false )') < versus.index('m_bBossSpawned = false')
assert '!player->edict()' in versus and 'player->entindex() <= 0' in versus and '!player->IsConnected()' in versus

print(f'PASS: {cases} source-predicate cases; native Scavenge cue/zero-score guard, competitive Survival record/reason and Versus panel order. No compiler/game invoked.')
