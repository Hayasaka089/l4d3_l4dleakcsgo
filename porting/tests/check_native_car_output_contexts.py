"""Check original car output records and real dispatch operands; no game/build."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
binary = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
source = (ROOT / 'game/server/props.cpp').read_bytes().decode('latin1')
car = source.split('class CCarProp :', 1)[1].split('class CCarGlassProp :', 1)[0]

def cstring(address):
    return binary[address:binary.index(b'\0', address)].decode()


# Constructor arguments establish actual names/defaults/flags, not guesses
# from modern documentation. The clocks are separate original convars.
for address, name, default in (
    (0x39f57c, 'car_alarm_distance', '750'),
    (0x39f601, 'car_alarm_chirp_distance', '350'),
    (0x39f5c1, 'car_alarm_duration', '15'),
    (0x39f641, 'car_alarm_chirp_interval', '3'),
    (0x39f681, 'car_alarm_chirp_duration', '1'),
):
    assert binary[address:address + 4] == bytes.fromhex('c744240c')
    assert struct.unpack_from('<I', binary, address + 4)[0] == 0
    assert binary[address + 8:address + 12] == bytes.fromhex('c7442408')
    assert cstring(struct.unpack_from('<I', binary, address + 12)[0]) == default
    assert binary[address + 16:address + 20] == bytes.fromhex('c7442404')
    assert cstring(struct.unpack_from('<I', binary, address + 20)[0]) == name
    assert f'ConVar {name}( "{name}", "{default}", FCVAR_NONE )' in source

assert 'gpGlobals->curtime + car_alarm_duration.GetFloat(), "CarAlarm"' in car
assert 'm_nextChirpTime = gpGlobals->curtime + car_alarm_chirp_interval.GetFloat()' in car
assert 'gpGlobals->curtime + car_alarm_chirp_duration.GetFloat(), "CarChirp"' in car

# DamageCustom is offset4c in the actual original damage datamap, not AmmoType.
assert struct.unpack_from('<I', binary, 0xf0b960 + 8)[0] == 0x4c
assert cstring(struct.unpack_from('<I', binary, 0xf0b960 + 4)[0]) == 'm_iDamageCustom'
assert struct.unpack_from('<I', binary, 0xf0b920 + 8)[0] == 0x48
assert binary[0x7f09d0:0x7f09d4] == bytes.fromhex('837b4cff')
assert binary[0x7f09da:0x7f09de] == bytes.fromhex('f6434808')
assert 'info.GetDamageCustom() != -1 && !( info.GetDamageType() & DMG_BURN )' in car
assert '( player->GetAbsOrigin() - GetAbsOrigin() ).LengthSqr() > distance * distance' in car
assert 'const float distance = car_alarm_distance.GetFloat();' in car

assert cstring(struct.unpack_from('<I', binary, 0x7f03eb)[0]) == 'weapon_fire'
assert struct.unpack_from('<I', binary, 0x7ee017)[0] == 0x7ee850
assert binary[0x7ee03d:0x7ee044] == bytes.fromhex('c683f416000001')
assert binary[0x7edff1:0x7edff3] == bytes.fromhex('765d')
event = car.split('void FireGameEvent(', 1)[1].split('void Chirp(', 1)[0]
assert 'car_alarm_chirp_distance.GetFloat()' in event
assert '.LengthSqr() >= distance * distance' in event
assert 'm_chirpPending = true;' in event
assert 'gpGlobals->curtime + 0.1f, "CarChirpStart"' in event
assert 'ClipRayToEntity' not in event and 'Weapon_ShootPosition' not in event
assert 'IsSurvivor' not in event
assert car.count('ListenForGameEvent( "weapon_fire" )') == 2
assert 'bullet_impact' not in car

# Disable's entire original body changes the disabled byte and clears touch;
# it neither calls an end output nor cancels the pending context think.
assert binary[0x7ed890:0x7ed8b3] == bytes.fromhex(
    '5589e58b4508c6801117000001c780d800000000000000'
    'c780dc000000000000005dc3')
disable = car.split('void InputDisable(', 1)[1].split('void InputSurvivorStandingOnCar', 1)[0]
assert 'm_startDisabled = true;' in disable
assert 'AlarmEndThink();' not in disable and 'SetContextThink(' not in disable
end = car.split('void AlarmEndThink()', 1)[1].split('void ChirpEndThink()', 1)[0]
assert 'm_alarmActive = false' not in end
start = car.split('void StartAlarm(', 1)[1].split('void OnRestore()', 1)[0]
assert start.index('ChirpEndThink();') < start.index('m_OnCarAlarmStart.FireOutput')
# Original damage-alarm route ends an outstanding chirp before alarm start.
assert binary[0x7f0b29] == 0xe8
assert 0x7f0b29 + 5 + struct.unpack_from('<i', binary, 0x7f0b2a)[0] == 0x7ee510
assert binary[0x7f0b00:0x7f0b07] == bytes.fromhex('c686f516000001')

# Tank damage has a separate broken latch, gated by triggered, not disabled
# or already broken. Repeated Tank hits therefore retain the end dispatch.
assert binary[0x7f0914:0x7f0917] == bytes.fromhex('83f808')
assert binary[0x7f0919:0x7f0920] == bytes.fromhex('80bef516000000')
assert binary[0x7f0925:0x7f092c] == bytes.fromhex('c6861017000001')
assert binary[0x7f0958:0x7f0974] == bytes.fromhex(
    '8d86ac16000083ec04890424c744240c000000008974240889742404')
assert binary[0x7f0974] == 0xe8
assert 0x7f0974 + 5 + struct.unpack_from('<i', binary, 0x7f0975)[0] == 0x62df10
tank = car.split('CTerrorPlayer *attacker =', 1)[1].split('// Native damage handler excludes', 1)[0]
condition = tank.split('{', 1)[0]
assert 'attacker->IsAlive()' not in condition and 'attacker->IsZombie()' in condition
assert 'ZOMBIE_CLASS_TANK && !m_alarmActive' in condition
assert 'm_alarmBroken' not in condition and 'm_startDisabled' not in condition
assert 'm_alarmBroken = true;' in tank
assert 'm_OnCarAlarmEnd.FireOutput( this, this );' in tank
assert 'ChirpEndThink();' not in tank
assert 'm_alarmBroken || m_startDisabled || m_alarmActive' in start

# Identify the virtual predicate instead of guessing that the slot is ghost.
is_bot = struct.unpack_from('<I', binary, 0xd0b6a8 + 0x778)[0]
assert is_bot == 0x796ca0
is_bot_code = bytes.fromhex('5589e58b45085d8b8050010000c1e80883e001c3')
assert binary[is_bot:is_bot + len(is_bot_code)] == is_bot_code
assert binary[0x7f0d4e:0x7f0d54] == bytes.fromhex('ff9078070000')
assert binary[0x7ef766:0x7ef76c] == bytes.fromhex('ff9078070000')
assert '!player->IsSurvivor() || player->IsBot()' in start

# A native panic request executes before the triggered latch/output. The
# source must consume its boolean result, not fire outputs unconditionally.
assert binary[0x7f0aee] == 0xe8
assert 0x7f0aee + 5 + struct.unpack_from('<i', binary, 0x7f0aef)[0] == 0x8652d0
assert binary[0x8652f3] == 0xe8
assert 0x8652f3 + 5 + struct.unpack_from('<i', binary, 0x8652f4)[0] == 0x8afd90
assert binary[0x865326] == 0xe9
assert 0x865326 + 5 + struct.unpack_from('<i', binary, 0x865327)[0] == 0x8ab2e0
assert struct.unpack_from('<f', binary, 12568560)[0] == 90.0
assert start.index('!TheDirector->OnMapInvokedPanicEvent( player, 1 )') < start.index('m_alarmActive = true;')
assert 'StartPanicEvent( 0, player )' not in start
director = (ROOT / 'game/server/terror/Director.cpp').read_bytes().decode('latin1')
dispatch = director.split('bool CDirector::OnMapInvokedPanicEvent(', 1)[1].split('void CDirector::OnPanicEventStarted', 1)[0]
assert dispatch.index('IsSurvivalMode()') < dispatch.index('OnMapInvokedPanicEventNonVirtual')
assert 'm_pSurvivalMode->StartSurvivalPanicEvent();' in dispatch
events = (ROOT / 'game/server/terror/Director/DirectorScriptedEventManager.cpp').read_bytes().decode('latin1')
request = events.split('bool CDirectorScriptedEventManager::OnMapInvokedPanicEventNonVirtual(', 1)[1].split('void CDirectorScriptedEventManager::UpdatePanicEvents', 1)[0]
assert 'nReason != 1 && nReason != 2 && timer.HasStarted() && !timer.IsElapsed()' in request
assert 'timer.Start( 90.0f );' in request and 'return false;' in request
assert director.count('m_MapInvokedPanicTimer.Invalidate();') == 2
survival = (ROOT / 'game/server/terror/Director/DirectorSurvivalMode.cpp').read_bytes().decode('latin1')
survival_request = survival.split('void CDirectorSurvivalMode::OnMapInvokedPanicEventNonVirtual(', 1)[1].split('void CDirectorSurvivalMode::SetupSpecialStageTimers', 1)[0]
assert 'StartSurvivalPanicEvent();' in survival_request
assert 'SpawnMob(' not in survival_request and 'SpawnMegaMob(' not in survival_request
assert 'ZombieMegaMobSize' not in survival_request
# Original active-state branch returns; only an inactive mode tail-calls start.
assert binary[0x8afd3a:0x8afd46] == bytes.fromhex('803b00743c83c4105b5e5dc3')
assert binary[0x8afd85] == 0xe9
assert 0x8afd85 + 5 + struct.unpack_from('<i', binary, 0x8afd86)[0] == 0x8af8c0

glass = source.split('class CCarGlassProp :', 1)[1]
assert binary[0x7efb6b:0x7efb6f] == bytes.fromhex('837b4cff')
assert binary[0x7efb71:0x7efb75] == bytes.fromhex('f6434808')
assert 'dynamic_cast<CCarProp *>( GetMoveParent() )' in glass
assert 'car && info.GetDamageCustom() != -1 && !( info.GetDamageType() & DMG_BURN )' in glass
assert glass.index('car->StartAlarm( info.GetAttacker() )') < glass.index('return BaseClass::OnTakeDamage( info )')

touch = car.split('void AlarmTouch(', 1)[1].split('void FireGameEvent(', 1)[0]
assert 'GetTeamNumber() != TEAM_SURVIVOR' in touch
assert 'HasPlayerControlledZombies()' in touch and 'IsDominatedBySpecialInfected()' in touch
assert 'void VPhysicsCollision(' not in car
assert 'DEFINE_ENTITYFUNC( AlarmTouch )' in car
assert 'SetTouch( NULL );' in disable
for at, target in ((0x7ef648, 0x4f6790), (0x7ef667, 0x4e6550)):
    assert binary[at] == 0xe8
    assert at + 5 + struct.unpack_from('<i', binary, at + 1)[0] == target
assert cstring(struct.unpack_from('<I', binary, 0x4f67dd)[0]) == 'playercontrolledzombies'

# The map input comes from the survivor's ground transition, not car polling.
assert cstring(struct.unpack_from('<I', binary, 0x99c52b)[0]) == 'SurvivorStandingOnCar'
assert binary[0x99c510:0x99c518] == bytes.fromhex('895c240c895c2408')
player_source = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_bytes().decode('latin1')
ground_changed = player_source.split('void CTerrorPlayer::OnGroundChanged(', 1)[1].split('void CTerrorPlayer::VPhysicsShadowUpdate', 1)[0]
assert 'pNewGround && IsSurvivor() && FClassnameIs( pNewGround, "prop_car_alarm" )' in ground_changed
assert 'AcceptInput( "SurvivorStandingOnCar", this, this, value, 0 )' in ground_changed
physics = (ROOT / 'game/shared/physics_main_shared.cpp').read_bytes().decode('latin1')
ground_setter = physics.split('void CBaseEntity::SetGroundEntity(', 1)[1].split('CBaseEntity *CBaseEntity::GetGroundEntity', 1)[0]
assert ground_setter.index('m_hGroundEntity = ground;') < ground_setter.index('OnGroundChanged( oldGround, ground );')
assert '#if defined( TERROR ) && defined( GAME_DLL )' in ground_setter
assert 'StandingThink' not in car and 'CarStanding' not in car

# Original activation emits the gameplay event after the map output and end
# callback setup. Its userid belongs to the responsible player, not the car.
assert cstring(struct.unpack_from('<I', binary, 0x7ef51f)[0]) == 'triggered_car_alarm'
assert cstring(struct.unpack_from('<I', binary, 0x7ef556)[0]) == 'userid'
assert 'event->SetInt( "userid", player->GetUserID() );' in start
assert start.index('m_OnCarAlarmStart.FireOutput') < start.index('CreateEvent( "triggered_car_alarm" )')
assert start.index('&CCarProp::AlarmEndThink') < start.index('CreateEvent( "triggered_car_alarm" )')
assert 'gameeventmanager->FireEvent( event );' in start

# The car and script API share Director's forbidden-target collection.
assert binary[0x7f0405] == 0xe8
assert 0x7f0405 + 5 + struct.unpack_from('<i', binary, 0x7f0406)[0] == 0x8722e0
assert binary[0x7f0b0e] == 0xe8
assert 0x7f0b0e + 5 + struct.unpack_from('<i', binary, 0x7f0b0f)[0] == 0x86ee30
assert binary[0x87230e:0x872314] == bytes.fromhex('8db074040000')
assert binary[0x86ee5e:0x86ee64] == bytes.fromhex('8db074040000')
assert 'TheDirector->RegisterForbiddenTarget( this );' in car
assert start.index('TheDirector->UnregisterForbiddenTarget( this );') < start.index('m_OnCarAlarmStart.FireOutput')
assert 'RegisterForbiddenTarget( target ? ToEnt( target ) : NULL );' in director
assert 'UnregisterForbiddenTarget( target ? ToEnt( target ) : NULL );' in director
register = director.split('void CDirector::RegisterForbiddenTarget(', 1)[1].split('void CDirector::ScriptUnregisterForbiddenTarget', 1)[0]
unregister = director.split('void CDirector::UnregisterForbiddenTarget(', 1)[1].split('bool CDirector::IsAnySurvivorBypassingTank', 1)[0]
assert 'm_forbiddenTargets.Find( handle )' in register and 'm_forbiddenTargets.AddToTail( handle )' in register
assert 'm_forbiddenTargets.FastRemove( index )' in unregister

for record, offset, name in (
    (0xf42b20, 0x1694, 'OnCarAlarmStart'),
    (0xf42b60, 0x16ac, 'OnCarAlarmEnd'),
    (0xf42ba0, 0x16c4, 'OnCarAlarmChirpStart'),
    (0xf42be0, 0x16dc, 'OnCarAlarmChirpEnd'),
):
    typ, member, actual_offset, flags, external = struct.unpack_from('<5I', binary, record)
    assert typ == 11 and actual_offset == offset and flags >> 16 & 0x10
    assert binary[external:binary.index(b'\0', external)].decode() == name
    assert f'DEFINE_OUTPUT( m_{name}, "{name}" )' in car
    assert f'm_{name}.FireOutput( this, this )' in car
    assert f'm_{name}.FireOutput( activator,' not in car

# Real dispatch sites: event address, self caller, self activator, zero delay.
# Three independent alarm-start paths use different saved-this registers.
for address, operands, call_address in (
    (0x7ef38e, '8d8394160000895c2408890424c744240c00000000895c2404', 0x7ef3a7),
    (0x7efdd0, '8d8794160000897c2408890424c744240c00000000897c2404', 0x7efde9),
    (0x7f0b40, '8d869416000089742408890424c744240c0000000089742404', 0x7f0b59),
    (0x7ee8fd, '8d83c4160000895c2408895c2404890424c744240c00000000', 0x7ee916),
    (0x7ee5e9, '8d83ac16000083ec04c744240c00000000895c2408895c2404890424', 0x7ee605),
    (0x7ee549, '8d83dc16000083ec04c744240c00000000895c2408895c2404890424', 0x7ee565),
):
    expected = bytes.fromhex(operands)
    assert binary[address:address + len(expected)] == expected
    assert binary[call_address] == 0xe8
    target = call_address + 5 + struct.unpack_from('<i', binary, call_address + 1)[0]
    assert target == 0x62df10

print('PASS: four car output records, six self/self dispatches and five original convar defaults.')
print('PASS: Disable keeps pending end callbacks; chirp ends before alarm; trigger remains latched.')
print('PASS: original damage field identity, burn/custom exclusion and source activation radius.')
print('PASS: Tank broken latch and end-output route, including repeated-hit eligibility.')
print('PASS: original weapon_fire event, strict shooter radius and delayed chirp scheduling.')
print('PASS: original IsBot slot and human-only damage/contact activation.')
print('PASS: panic permission precedes alarm output; Survival routing and separate map cooldown.')
print('PASS: repeated map panic requests do not synthesize extra Survival mobs.')
print('PASS: car glass keeps native burn/custom exclusions before parent activation and base damage.')
print('PASS: car touch requires dominated survivor/player-zombie mode; normal physics keeps base route.')
print('PASS: ground transition delivers original player/player map input; synthetic car polling removed.')
print('PASS: triggered_car_alarm event preserves responsible userid and native output/scheduling order.')
print('PASS: native car register/unregister use the same forbidden-target registry as VScript.')
print('Full alarm eligibility, save/restore, proximity and runtime behavior remain outside this check.')
