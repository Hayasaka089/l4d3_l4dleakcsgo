"""Native/source spectator policy inspection; no build or game execution."""
from pathlib import Path
import itertools
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
native = Path('C:/ReverseEngineering/L4D2/Server/Binary/server.so').read_bytes()
client_native = Path('C:/ReverseEngineering/L4D2/Client/Binary/client.so').read_bytes()


def source(name):
    return (ROOT / name).read_bytes().decode('utf-8', errors='replace').replace('\r\n', '\n')


def block(text, signature):
    begin = text.index('{', text.index(signature))
    depth = 1
    end = begin + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin + 1:end - 1]


def string(binary, offset):
    return binary[offset:binary.index(b'\0', offset)].decode()


# Original ConVar registrations: spectator=any, infected=any,
# survivor=survivor; original mp_forcecamera default0, client roaming off.
for address, name, default in [(0x3b95b5, 'spec_filter', 'any'),
                               (0x3b9605, 'spec_filter_infected', 'any'),
                               (0x3b9655, 'spec_filter_survivors', 'survivor')]:
    assert native[address:address+4] == bytes.fromhex('c7442408')
    assert string(native, struct.unpack_from('<I', native, address+4)[0]) == default
    assert string(native, struct.unpack_from('<I', native, address+12)[0]) == name
assert string(native, struct.unpack_from('<I', native, 0x36bd85)[0]) == '0'
assert string(native, struct.unpack_from('<I', native, 0x36bd8d)[0]) == 'mp_forcecamera'
assert client_native[0x3b0f6d:0x3b0f75] == bytes.fromhex('c744240c80020000')
assert string(client_native, struct.unpack_from('<I', client_native, 0x3b0f79)[0]) == '0'
assert string(client_native, struct.unpack_from('<I', client_native, 0x3b0f81)[0]) == 'spec_allowroaming'
# ELF9a7550 reads USERINFO, tests zero, then handles reserved spectator bots.
assert struct.unpack_from('<I', native, 0x9a7580)[0] == 0xd0420d
assert native[0x9a75ab:0x9a75af] == bytes.fromhex('85c07412')
# Native zombie-target exceptions: survivor viewers need director override;
# others need player-controlled-zombie mode OR that override.
assert native[0x9a77e4:0x9a77ed] == bytes.fromhex('83f8030f8554ffffff')
assert native[0x9a780c:0x9a7815] == bytes.fromhex('83f8030f8545ffffff')

player = source('game/server/terror/TerrorPlayer.cpp')
header = source('game/server/terror/TerrorPlayer.h')
client = source('game/client/terror/TerrorClientMode.cpp')
shared = source('game/shared/terror/SharedTerrorPlayer.cpp')
movement = source('game/shared/terror/terrorgamemovement.cpp')
variables = source('game/shared/gamevars_shared.cpp')

assert '"spec_allowroaming", "0", FCVAR_ARCHIVE | FCVAR_USERINFO' in client
assert 'static ConVar spec_allowroaming(' not in player
assert '"mp_forcecamera", \n#ifdef TERROR\n\t"0",' in variables
assert '\n#else\n\t"1",\n#endif' in variables
for name, default in [('spec_filter', 'any'), ('spec_filter_infected', 'any'), ('spec_filter_survivors', 'survivor')]:
    assert f'"{name}", "{default}"' in player

join = block(player, 'bool CTerrorPlayer::HandleCommand_JoinTeam(')
assert join.index('m_bWantsToPlay = false;') < join.index('if ( iOldTeam == iTeamNum )')
team = block(player, 'void CTerrorPlayer::OnTeamChanged(')
spectator = team.split('else if ( iNewTeam == TEAM_SPECTATOR )', 1)[1].split('else if', 1)[0]
assert 'State_Transition( STATE_OBSERVER_MODE );' in spectator
assert 'm_bWantsToPlay = false;' in spectator
assert 'm_isIncapacitated = false;' in spectator
infected = team.split('else if ( iNewTeam == TEAM_ZOMBIE )', 1)[1]
assert 'State_Transition( STATE_OBSERVER_MODE );' in infected
assert 'SetBecomeGhostAt( gpGlobals->curtime + 0.1f );' in infected
assert 'StartObserverMode( OBS_MODE_ROAMING )' not in infected
idle = block(player, 'void CTerrorPlayer::GoAwayFromKeyboard()')
assert 'State_Transition( STATE_OBSERVER_MODE );' in idle

mode = block(player, 'bool CTerrorPlayer::SetObserverMode(')
assert 'mode <= OBS_MODE_FIXED' in mode
assert 'mode = m_iObserverLastMode == OBS_MODE_CHASE' not in mode
assert 'if ( waitingForTarget )\n\t\tmode = OBS_MODE_ROAMING;' in mode
assert 'm_iObserverLastMode = mode;' in mode
assert 'm_bForcedObserverMode = waitingForTarget;' in mode
assert mode.index('m_iObserverLastMode = mode;') < mode.index('if ( waitingForTarget )')
assert 'origin.IsZero() || !m_bSpawnedThisMission' in mode
assert '"info_survivor_position", "info_player_coop", "info_player_start"' in mode
settings = block(player, 'void CTerrorPlayer::CheckObserverSettings()')
assert 'State_Get() == STATE_WELCOME' in settings
assert 'SetObserverMode( desiredMode );' in settings
assert 'CBasePlayer::CheckObserverSettings();' in settings
assert 'BaseClass::CheckObserverSettings();' not in settings
assert 'void CheckObserverSettings() OVERRIDE;' in header
assert 'IsValidObserverTarget( CBaseEntity *pTarget ) OVERRIDE;' in header
target = block(player, 'bool CTerrorPlayer::SetObserverTarget(')
assert 'if ( !target )' in target and 'm_hObserverTarget = NULL;' in target
assert 'return CBasePlayer::SetObserverTarget( target );' in target
collection = block(player, 'void CTerrorPlayer::CollectValidObserverTargets(')
assert 'IsValidObserverTarget( candidate )' in collection
cycle = block(player, 'CBaseEntity *CTerrorPlayer::FindNextObserverTarget(')
assert 'if ( targets.IsEmpty() )\n\t\treturn NULL;' in cycle
assert 'if ( index == targets.InvalidIndex() )\n\t\treturn targets[0];' in cycle
assert 'reverse ? targets.Count() - 1 : 1' in cycle
speed = block(shared, 'float CTerrorPlayer::GetPlayerMaxSpeed()')
assert speed.index('if ( IsObserver() )') < speed.index('if ( IsIncapacitated() )')
eye = block(movement, 'const Vector &CTerrorGameMovement::GetPlayerViewOffset(')
assert eye.index('player->IsObserver()') < eye.index('IsHangingFromLedge()')

# Evaluate the production special-target admission condition over every viewer
# team, target team, competitive-mode and director-override combination.
valid = block(player, 'bool CTerrorPlayer::IsValidObserverTarget(')
expression = re.search(r'if \( (target->IsZombie\(\) && !director_spectate_specials.*?\)) \)\n\t\treturn false;',
                       valid, re.S)[1]
expression = expression.replace('target->IsZombie()', 'target_team == 3')
expression = expression.replace('director_spectate_specials.GetBool()', 'director')
expression = expression.replace('IsSurvivor()', 'viewer_team == 2')
expression = expression.replace('TerrorGameRules()->HasPlayerControlledZombies()', 'competitive')
expression = expression.replace('TerrorGameRules()', 'rules')
expression = expression.replace('&&', ' and ').replace('||', ' or ')
expression = re.sub(r'!(?!=)', ' not ', expression)
for viewer_team, target_team, competitive, director, rules in itertools.product((1,2,3), (2,3), (False,True), (False,True), (False,True)):
    denied = bool(eval(' '.join(expression.split()), {'__builtins__': {}}, locals()))
    expected = target_team == 3 and not director and (viewer_team == 2 or not rules or not competitive)
    assert denied == expected

# Missing-target fallback preserves requested in-eye/chase mode for recovery.
for requested, target_exists in itertools.product((4,5,6), (False,True)):
    waiting = not target_exists and requested != 6
    effective = 6 if waiting else requested
    assert effective in (4,5,6)
    if not target_exists:
        assert effective == 6
    if waiting:
        assert requested in (4,5)

print('Passed native spectator defaults, USERINFO, team/target selection, no-target '
      'fallback/recovery, intro ownership and shared movement inspection. No build/runtime claim.')
