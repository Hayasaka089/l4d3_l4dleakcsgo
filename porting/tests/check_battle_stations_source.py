"""Read-only native NAV battle-station evidence and production wiring checks."""
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
BINARY = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()


def read(name):
    return (ROOT / name).read_text(encoding='utf-8').replace('\r\n', '\n')


def native_string(address):
    return BINARY[address:BINARY.index(0, address)].decode('ascii')


# Independent native data: each station accommodates one survivor per 75x75,
# and retained visible stations have a squared-distance hysteresis of 0.5.
assert abs(struct.unpack_from('<f', BINARY, 0xcfb8f4)[0] - 1 / 5625) < 1e-10
assert struct.unpack_from('<f', BINARY, 0xbebe00)[0] == 0.5
assert native_string(0xcfbca4) == 'sb_max_battlestation_range_from_human'
assert native_string(0xcfbccc) == 'sb_battlestation_give_up_range_from_human'
assert native_string(0xcfbd64) == 'sb_battlestation_human_hold_time'
# Original legs dispatcher checks NAV 0x140 and searches within 500 units.
assert BINARY[0x9505ce:0x9505d8] == bytes.fromhex('f7802c01000040010000')
assert BINARY[0x95062c:0x950634] == bytes.fromhex('c744240c0000fa43')
# Original station selector random delay is .5..2; root scans every3..5.
assert BINARY[0x9426cb:0x9426da] == bytes.fromhex('c744240400000040c704240000003f')
assert BINARY[0x950513:0x950522] == bytes.fromhex('c74424040000a040c7042400004040')

base = 'game/server/terror/SurvivorBot/behavior/'
action = read(base + 'survivor_legs_battle_stations.cpp')
collector = action.split('class CollectBattleStations', 1)[1].split('static void GatherStations', 1)[0]
assert 'SPAWN_BATTLEFIELD | SPAWN_FINALE' in collector
assert collector.index('return false;') < collector.index('areas.AddToTail')
assert 'SPAWN_BATTLESTATION' in collector
assert 'stations, range, 0, TEAM_ANY' in action
assert '500.0f' in action and 'RandomFloat( 3.0f, 5.0f )' in action
assert 'RandomFloat( 0.5f, 2.0f )' in action
assert 'STILLNESS_BODY' in action and 'GetStillTime( STILLNESS_BODY )' in action
assert '/ 5625.0f' in action and '0.5f * distance' in action
assert 'GetPlayerCount( TEAM_SURVIVOR )' in action
assert 'humanArea->IsPotentiallyVisible' in action
assert 'IsDamaging()' in action and 'IsBlocked( TEAM_SURVIVOR )' in action
assert 'm_path.Compute( me, m_station->GetCenter(), cost )' in action
assert 'm_path.Update( me )' in action
assert 'TryFireAt' not in action and 'ReleaseFireButton' not in action
for stem in ('survivor_legs_stay_close', 'survivor_legs_move_on'):
    cpp = read(base + stem + '.cpp')
    assert 'm_battleStationScanTimer.Invalidate()' in cpp
    assert 'SurvivorLegsBattleStations::ShouldStart( me, m_battleStationScanTimer )' in cpp
    assert 'SuspendFor( new SurvivorLegsBattleStations' in cpp
    assert cpp.index('SurvivorMainActionOwnsMovement(') < cpp.index('SurvivorLegsBattleStations::ShouldStart(')
events = read('game/server/terror/Director/DirectorScriptedEventManager.h')
assert '? m_bBattlefieldSuppressed && !m_bSpecialRespawn' in events
assert ': m_eFinaleStage == FINALE_HORDE_ESCAPE' in events
print('Passed native battle-station masks/ranges/timers/occupancy constants and both production legs callers. No compiler/game invoked. Native pace, precise station positioning and runtime behavior remain unverified.')
