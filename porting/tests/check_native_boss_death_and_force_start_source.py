"""Native/source checks for real deaths, recipient policy and Versus boundaries.

Read-only: no compiler, engine launch, or script VM. The matrix exercises
the predicates extracted from the current production source, not gameplay.
"""
from pathlib import Path
from itertools import product
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so')
binary = NATIVE.read_bytes()


def read(name):
    return (ROOT / name).read_text(encoding='utf-8')


def body(source, signature):
    start = source.index('{', source.index(signature))
    pos, depth = start + 1, 1
    while depth:
        depth += (source[pos] == '{') - (source[pos] == '}')
        pos += 1
    return source[start:pos]


def first_condition(source):
    start = source.index('if (') + 3
    pos, depth = start + 1, 1
    while depth:
        depth += (source[pos] == '(') - (source[pos] == ')')
        pos += 1
    return source[start + 1:pos - 1].strip()


def truth(expression, substitutions, values):
    for old, new in substitutions:
        expression = expression.replace(old, new)
    expression = expression.replace('&&', ' and ').replace('||', ' or ')
    expression = re.sub(r'!(?!=)', ' not ', expression).strip()
    expression = ' '.join(expression.split())
    assert re.fullmatch(r'[\w\s()<>!=]+', expression), expression
    return bool(eval(expression, {'__builtins__': {}}, values))


director = read('game/server/terror/Director.cpp')
rules = read('game/shared/terror/TerrorGameRules.cpp')
versus = read('game/server/terror/Director/DirectorVersusMode.cpp')
music = read('game/server/terror/Music.cpp')

# Music vtable +0x48, native recipient iterator, cooperative team gate.
assert struct.unpack_from('<I', binary, 0xceddc8 + 0x48)[0] == 0x8e3b70
assert binary[0x9d77f7:0x9d77fa] == bytes.fromhex('ff5048')
assert binary[0x9d7868:0x9d786b] == bytes.fromhex('83f802')
assert struct.unpack_from('<f', binary, 0xc02044)[0] == struct.unpack('<f', struct.pack('<f', .8))[0]

owner = body(rules, 'void CTerrorGameRules::PlayerKilled(')
assert owner.index('TheDirector->OnInfectedPlayerDeath( pPlayer )') < owner.index('DeathNoticeForInfected(')
assert 'TheDirector && pPlayer->IsZombie()' in owner
death = body(director, 'void CDirector::OnInfectedPlayerDeath(')
assert death.index('ReleaseSpecialSpawnSlot( victim )') < death.index('victim->IsGhost()') < death.index('OnInfectedDeathIntensity(')
assert 'OnTankDied( victim )' in death
assert 'zombieClass >= ZOMBIE_CLASS_SMOKER && zombieClass <= ZOMBIE_CLASS_CHARGER' in death
assert 'CBaseMusic::DispatchBossDefeated( zombieClass )' in death
assert 'CreateEvent(' not in death and 'FireEvent(' not in death
listener = body(director, 'void CDirector::FireGameEvent(')
listener_death = listener.split('FStrEq( eventName, "player_death" )', 1)[1].split('FStrEq( eventName, "player_incapacitated" )', 1)[0]
assert 'OnInfectedPlayerDeath(' not in listener_death and 'OnTankDied(' not in listener_death and 'DispatchBossDefeated(' not in listener_death

tank = body(director, 'void CDirector::OnTankDied(')
assert tank.index('m_iTankCount = 0;') < tank.index('++m_iTankCount;') < tank.index('CBaseMusic::DispatchBossDefeated( ZOMBIE_CLASS_TANK )')
assert 'm_iTankCount - 1' not in tank
tank_predicate = first_condition(tank)
tank_substitutions = [('player != victim', 'other'), ('player->IsConnected()', 'connected'), ('player->IsAlive()', 'alive'), ('player->IsZombie()', 'zombie'), ('player->IsGhost()', 'ghost'), ('player->GetZombieClass() == ZOMBIE_CLASS_TANK', 'is_tank'), ('player', 'present')]
cases = 0
for vals in product((False, True), repeat=7):
    present, other, connected, alive, zombie, ghost, is_tank = vals
    expected = present and other and connected and alive and zombie and not ghost and is_tank
    assert truth(tank_predicate, tank_substitutions, dict(zip(('present','other','connected','alive','zombie','ghost','is_tank'), vals))) == expected
    cases += 1

dispatch = body(music, 'void CBaseMusic::DispatchBossDefeated(')
assert 'HasPlayerControlledZombies()' in dispatch
assert 'GetTankCount() > 0' in dispatch
recipient = first_condition(dispatch[dispatch.index('for ( int i'):])
for present, connected, competitive, survivor in product((False, True), repeat=4):
    assert truth(recipient, [('player->IsConnected()', 'connected'), ('player->IsSurvivor()', 'survivor'), ('allPlayers', 'competitive'), ('player', 'present')], locals()) == (not present or not connected or (not competitive and not survivor))
    cases += 1
assert 'music->OnBossDefeated( nClass )' in dispatch and 'StopPlayingForPlayer(' in dispatch

force = body(versus, 'void CDirectorVersusMode::ForceStart(')
update = body(versus, 'void CDirectorVersusMode::Update(')
guard = first_condition(force)
force_substitutions = [('TerrorGameRules()->IsVersusMode()', 'is_versus'), ('TerrorGameRules()->IsFinaleEscapeCommitted()', 'escaped'), ('TheDirector->HasSurvivorLeftSafeArea()', 'left'), ('TheDirector->IsInIntro()', 'intro'), ('TheDirector->IsInTransition()', 'transition'), ('TheDirector->GetSessionManager()->IsTeamFrozen()', 'frozen'), ('TheDirector->GetSessionManager()', 'session'), ('TerrorGameRules()', 'has_rules'), ('TheDirector', 'director_present'), ('m_bRoundFinished', 'finished')]
names = ('director_present','has_rules','is_versus','finished','escaped','left','intro','transition','session','frozen')
for vals in product((False, True), repeat=len(names)):
    d, r, vs, done, escaped, left, intro, transition, session, frozen = vals
    expected = not d or not r or not vs or done or escaped or left or intro or transition or (session and frozen)
    assert truth(guard, force_substitutions, dict(zip(names, vals))) == expected
    cases += 1
assert 'player->IsConnected() && player->GetTeamNumber() == TEAM_SURVIVOR' in force
assert 'SF_DOOR_IGNORE_USE' in force and 'ACT_DOOR_ANIMTOUNLOCK' in force
assert 'm_RoundTimer.Start( 0.8f )' in force and 'OnFirstSurvivorLeftSafeArea()' in force
assert 'CreateEvent(' not in force and 'FireEvent(' not in force
assert 'GetAliveSurvivorCount() == 0' in update and 'm_RoundTimer.Invalidate()' in update

restart = body(rules, 'void CTerrorGameRules::CheckRestartRound()')
assert restart.index('TerrorIsMapValid( s_versusNextMap.Get() )') < restart.index('engine->ChangeLevel( s_versusNextMap.Get(), NULL )')
assert restart.index('s_versusNextMap = "";') < restart.index('m_bIsTransitioningToNextMap = false;') < restart.index('BeginTerrorCompetitiveEndGame();')
assert 'FireTerrorVersusRoundEnd(' not in restart
print(f'PASS: {cases} source-predicate combinations; native recipient slot and retry, actual death owner, Versus force-start and missing-map handoff. No compiler/game invoked.')
