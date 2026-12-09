"""Source/native audit and numerical regressions; never compiles or launches."""
from pathlib import Path
import bisect
import math
import re
import struct

ROOT = Path(__file__).resolve().parents[2]


def read(name):
    return (ROOT / name).read_bytes().decode('utf-8', errors='replace').replace('\r\n', '\n')


base = 'game/shared/terror/ZombieBot/Infected/'
native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
assert struct.unpack_from('<I', native, 0xd19a08 + 80 * 4)[0] == 0x52e440
assert struct.unpack_from('<f', native, 0xc09df8)[0] == 75.0
assert 'return 75.0f;' in read(base + 'ZombieBotLocomotion.cpp')

path = read('game/server/NextBot/Path/NextBotPathFollow.cpp')
adjust = path.split('void PathFollower::AdjustSpeed( INextBot *bot )', 1)[1].split('\n}', 1)[0]
assert adjust.index('JUMP_OVER_GAP') < adjust.index('if ( m_maxSpeed > 0.0f )')
assert 'mover->SetDesiredSpeed( mover->GetRunSpeed() );\n\t\treturn;' in adjust
assert '#ifdef TERROR\n\t// Ambient paths' in adjust
header = read('game/server/NextBot/Path/NextBotPathFollow.h')
assert 'float m_maxSpeed = 0.0f;' in header
for action, value in [('InfectedWander', 'GetWalkSpeed()'), ('InfectedAlert', 'GetWalkSpeed()'),
                      ('InfectedAmbientMob', 'GetWalkSpeed() * 0.7f'), ('InfectedShamble', 'GetWalkSpeed() * 0.7f')]:
    source = read(base + action + '.cpp')
    limit = f'me->GetLocomotionInterface()->{value}'
    if action != 'InfectedAlert':
        limit = f'body->GetAmbientGaitSpeed( {limit} )'
    assert f'm_path.SetMaxSpeed( {limit} );' in source
    assert source.index('m_path.SetMaxSpeed(') < source.rindex('m_path.Update( me );')
# Chase now owns a separate path follower, rather than reusing the ambient cap.
assert 'PathFollower m_path;' in read(base + 'InfectedWander.h')
assert 'InfectedChasePath m_chasePath;' in read(base + 'ChaseVictim.h')
assert 'new ChaseVictim(' in read(base + 'InfectedWander.cpp')
assert 'SetMaxSpeed(' not in read(base + 'ChaseVictim.cpp')
assert 'COMMON_SPAWN_WANDER )' in read('game/server/terror/terror_nav_area.cpp')
manager = read('game/server/terror/ZombieManager.cpp')
assert 'if ( directive == COMMON_SPAWN_AMBIENT && !pInfected->IsFallenSurvivor() )\n\t\tpInfected->RunAmbientMob();' in manager
assert 'if ( isMob && !pInfected->IsFallenSurvivor() )\n\t\tpInfected->AttackSurvivorTeam();' in manager

# Run the production curvature expression against straight/turning paths.
expression = re.search(r'float speed = (.*);', adjust)[1]
expression = expression.replace('mover->GetRunSpeed()', 'run').replace('mover->GetWalkSpeed()', 'walk')
expression = expression.replace('data.curvature', 'curvature').replace('fabs', 'abs')
for run in (190.0, 250.0, 275.0):
    for curvature in (0.0, 0.2, 0.75, 1.0):
        speed = eval(expression, {'__builtins__': {}, 'abs': abs}, dict(run=run, walk=75., curvature=curvature))
        assert min(speed, 75.) == 75.
        assert min(speed, 52.5) == 52.5
        if curvature == 0:
            assert speed == run  # Uncapped chase paths still run.

body = read(base + 'ZombieBotBody.cpp')
assert 'groundSpeed > 0.0f ? MIN( speedLimit, groundSpeed ) : speedLimit' in body
assert 'MIN( 1.0f, m_host->GetAbsVelocity().Length2D() / groundSpeed )' in body

# The old governor could overshoot slow gaits and could not brake after a chase.
ground = read('game/server/NextBot/NextBotGroundLocomotion.cpp')
assert '( maxSpeed - forwardSpeed ) / deltaT' in ground
assert '( forwardSpeed - maxSpeed ) / deltaT' in ground
assert 'm_acceleration -= deceleration * m_moveVector;' in ground
assert '#else\n\t\t\tm_acceleration += governor * GetMaxAcceleration() * m_moveVector;' in ground
for dt in (1/60, 1/30, 0.1, 0.2):
    for target in (52.5, 75., 250.):
        speed = 0.
        for _ in range(200):
            governor = 1. - (speed / target) ** 4
            speed += min(governor * 500., (target - speed) / dt) * dt
            assert 0. <= speed <= target + 1e-9
        speed = 275.
        for _ in range(math.ceil(1. / dt)):
            speed -= min(500., (speed - target) / dt) * dt
            assert speed >= target - 1e-9
        assert abs(speed - target) < 1e-8

server = read(base + 'Infected.cpp')
client = read('game/client/terror/c_infected.cpp')
assert 'SENDINFO( m_flNextBotUpdateInterval ), 0, SPROP_NOSCALE' in server
assert 'RECVINFO( m_flNextBotUpdateInterval )' in client
for method, next_method in [('Spawn()', 'void Infected::UpdateOnRemove'),
                             ('OnRestore()', 'ILocomotion *Infected::GetLocomotionInterface')]:
    body = server.split('void Infected::' + method, 1)[1].split(next_method, 1)[0]
    assert 'SetSimulatedEveryTick( false );' in body
    assert 'SetAnimatedEveryTick( false );' in body
    assert 'm_flNextBotUpdateInterval = InfectedInterpolationInterval();' in body
assert 'm_flNextBotUpdateInterval = InfectedInterpolationInterval();\n\tBaseClass::Update();' in server
assert 'Interp_UpdateInterpolationAmounts( GetVarMapping() );' in client
assert 'return MAX( amount, m_flNextBotUpdateInterval.Get() );' in client
assert 'IsClientCreated() || m_bClientSideRagdoll' in client
assert '#ifdef TERROR\n\tvirtual float GetInterpolationAmount( int flags );' in read('game/client/c_baseentity.h')
# Keep server cycle/events authoritative, rather than doubling animation on clients.
body = read(base + 'ZombieBotBody.cpp')
assert 'm_host->StudioFrameAdvance();\n\tm_host->DispatchAnimEvents( m_host );' in body
assert 'm_bClientSideAnimation = true' not in client

# The run-up starts at its own range; only the active clip's marker can deal damage.
attack = read(base + 'InfectedAttack.cpp')
assert 'distToVictim <= runningAttackRange' in attack
assert 'MIN( meleeRange, z_attack_on_the_run_range.GetFloat() )' not in attack
assert attack.index('body->StartActivityWithFallback( ACT_TERROR_ATTACK_MOVING') < attack.index('me->PrepareMeleeAttack( m_victim )')
assert '!body || !body->IsMeleeEventFromCurrentActivity( event )' in server
assert 'IsRangeLessThan( target, z_attack_max_range.GetFloat() )' in server
assert 'event.m_pSourceLayer == m_host->GetAnimOverlay( m_gestureLayer )' in body
assert 'event.m_nSourceSequence == m_currentSequence' in body
overlay = read('game/server/BaseAnimatingOverlay.cpp')
assert 'flLastVisibleCycle = 1.0f;' in overlay
assert 'event.m_pSourceLayer = this;' in overlay
assert '!IsStumbling() && !movingBulletHit' in server
for action in ('InfectedAttack', 'ChaseVictim'):
    injured = read(base + action + '.cpp').split(f'{action}::OnInjured', 1)[1]
    assert injured.index('DMG_BULLET | DMG_BUCKSHOT') < injured.index('TrySuspendFor')

# Demonstrate the buffer problem: hold the newest received sample when there is
# no future sample, as Source interpolation does without extrapolation. At 10Hz
# a one-tick buffer produces held frames/jumps; the scheduling horizon brackets
# each render sample even with permitted two-tick scheduling slides.
def render_steps(tick, buffer):
    cadence = max(1, math.floor(0.1 / tick + .5))
    times = [0.]
    for i in range(100):
        times.append(times[-1] + (cadence + (2 if i % 3 == 0 else 0)) * tick)
    samples = []
    for frame in range(120, 600):
        now = frame / 120.
        received = bisect.bisect_right(times, now) - 1
        target = now - buffer
        samples.append(min(target, times[received]) * 75.)
    return [b - a for a, b in zip(samples, samples[1:])]

for tick in (1/30, 1/60, 1/64):
    horizon = (max(1, math.floor(.1 / tick + .5)) + 2 + 1) * tick
    old = render_steps(tick, tick)
    new = render_steps(tick, horizon)
    assert min(old) == 0. and max(old) > 1.
    assert all(abs(delta - 75./120) < 1e-9 for delta in new)

print('Passed native walk speed, ambient/chase route policy, acceleration/braking and '
      '30/60/64-tick interpolation regressions. Build and in-game smoothness remain unverified.')
