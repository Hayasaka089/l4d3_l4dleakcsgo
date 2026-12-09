"""Inspect native transition states and the port's restart/output lifecycle."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_logic_auto_dispatch import audit, terror_source

native = Path('C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
binary = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()

def function(name):
    start = native.index('//===== FUN_' + name)
    return native[start:native.find('//===== ', start + 15)]

def read(name):
    data = (ROOT / name).read_bytes()
    try:
        return data.decode('utf-8').replace('\r\n', '\n')
    except UnicodeDecodeError:
        return data.decode('cp1252').replace('\r\n', '\n')

assert audit()['findings'] == []  # Narrow dispatch defects only; not full parity.
assert 'param_1 + 0x28c' in function('008727a0')
assert 'DAT_00ffdb68' in function('008727a0')
assert 'param_1 + 0x28e' in function('00872780')
assert 'FUN_00871a70' in function('00872780')
assert '"restoreState",0' in function('008f60d0')
assert 'param_1 + 0x28c' not in function('00872780')
for address, expected in [
    (0x863a6c, '88 83 8e 02 00 00'),   # consume pending into prior flag
    (0x863d28, 'c6 83 8c 02 00 00 01'), # initialize restoration current flag
    (0x877a4d, 'c6 83 8e 02 00 00 01'), # synchronous restart prior flag
    (0x877a5b, 'c6 83 8c 02 00 00 01'), # synchronous restart current flag
    (0x877ae6, 'c6 83 8c 02 00 00 00'), # clear current after round restart
    (0x86869f, 'c6 87 8c 02 00 00 00'), # completed roster restore
]:
    data = bytes.fromhex(expected)
    assert binary[address:address + len(data)] == data

director = read('game/server/terror/Director.cpp')
constructor = director.split('CDirector::CDirector()')[1].split('CDirector::~CDirector()')[0]
assert 'm_bTransitionInProgress = false' in constructor
assert 'm_bWasInTransition = false' in constructor
reset = director.split('void CDirector::Reset( void )')[1].split('void CDirector::OnLevelInit')[0]
assert 'm_bTransitionInProgress =' not in reset and 'm_bWasInTransition =' not in reset
load = director.split('void CDirector::OnLevelInit')[1].split('void CDirector::OnLevelShutdown')[0]
assert load.index('m_bWasInTransition = s_bPendingLevelTransition') < load.index('s_bPendingLevelTransition = false') < load.index('m_bTransitionInProgress = m_bWasInTransition') < load.index('Reset();')
queries = director.split('bool CDirector::IsInTransition')[1].split('void CDirector::ProcessTransitionRestoration')[0]
assert 's_bPendingLevelTransition || m_bTransitionInProgress' in queries
assert 's_bPendingLevelTransition || m_bWasInTransition' in queries
assert 'm_bScenarioEnding' not in queries
begin = director.split('void CDirector::BeginRoundRestart')[1].split('void CDirector::EndRoundRestart')[0]
end = director.split('void CDirector::EndRoundRestart')[1].split('void CDirector::OnRoundRestart')[0]
assert 'm_bWasInTransition = true' in begin and 'm_bTransitionInProgress = true' in begin
assert 'm_bTransitionInProgress = false' in end and 'm_bWasInTransition =' not in end

restoration = director.split('void CDirector::ProcessTransitionRestoration')[1].split('bool CDirector::HasSurvivorLeftSafeArea')[0]
assert 'survivors == restoredSurvivors && infected == restoredInfected' in restoration
assert 'survivorPlayers == 4 && infectedPlayers == 4' in restoration
assert 'GetNumPlayers()' in restoration and '!bot->GetHumanSpectator()' in restoration
assert 'm_bTransitionInProgress = false' in restoration
player = read('game/server/terror/TerrorPlayer.cpp')
counts = player.split('void GetTerrorTransitionPlayerCounts')[1].split('// server.so 0x009a21e0')[0]
assert 'GetInt( "teamNumber" ) != team' in counts
assert 'GetInt( "restoreState" ) != 0' in counts
assert 'IsAlive' not in counts and 'gpGlobals->maxClients' not in counts

# Strict boundary from native00503cf0: active restoration overrides the clock;
# after restoration a prior transition only permits the first second.
rules = read('game/shared/terror/TerrorGameRules.cpp')
query = rules.split('bool CTerrorGameRules::InRoundRestart')[1].split('void CTerrorGameRules::TerminateRound')[0]
expression = query.split('return TheDirector->WasInTransition() && ')[1].split(';')[0]
expression = expression.replace('gpGlobals->curtime', 'now').replace('m_fLevelStartTime', 'epoch').replace('1.0f', '1.0')
for epoch in [0.0, 15.0, 1000.0]:
    assert eval(expression, {}, dict(now=epoch + 0.999, epoch=epoch))
    assert not eval(expression, {}, dict(now=epoch + 1.0, epoch=epoch))
    assert not eval(expression, {}, dict(now=epoch + 1.001, epoch=epoch))
assert query.index('IsInTransition()') < query.index('return true;') < query.index('WasInTransition()')
auto = terror_source(read('game/server/logicauto.cpp'))
assert 'FireGameEvent' not in auto and 'CGameEventListener' not in auto
assert auto.count('m_OnMultiNewRound.FireOutput(NULL, this)') == 1
print('Passed native state writes, saved-roster accounting, reset-state scope, strict restart-time boundary and exclusive gated logic_auto dispatch. Full roster/runtime parity remains unverified.')
