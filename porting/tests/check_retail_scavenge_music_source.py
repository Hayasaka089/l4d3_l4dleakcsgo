"""Original binary/music data versus the restored Scavenge delivery path.

Read-only source/binary checks. Does not load DLLs, compile, or run the game.
"""
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_native_outputs import RETAIL

binary = RETAIL.read_bytes()
assert struct.unpack_from('<I', binary, 0xceddc8 + 0x14c)[0] == 0x8e4900
for level in range(1, 11):
    pointer = struct.unpack_from('<I', binary, 0xcedf1c + level * 4)[0]
    cue = binary[pointer:binary.index(b'\0', pointer)].decode('ascii')
    assert cue == f'Event.ScavengeLevel_{level:02}'
# Recovered ConVar constructor arguments, not guessed from similarly named vars.
beat_ctor = binary[0x3af38d:0x3af3b9]
assert b'\xc7\x44\x24\x04\x4f\xc4\xce\x00' in beat_ctor
assert binary[0xcec44f:binary.index(b'\0', 0xcec44f)] == b'music_dynamic_scavenge_beat'
assert b'\xc7\x44\x24\x0c\0\x40\0\0' in beat_ctor
manager_ctor = binary[0x374380:0x3743b9]
assert b'\xc7\x44\x24\x0c\0\x40\0\0' in manager_ctor
assert binary[0xc18cdf:binary.index(b'\0', 0xc18cdf)] == b'music_manager'
# The native leaf's team test reads CBaseEntity::m_iTeamNum, not connection state.
assert struct.unpack_from('<I', binary, 0xf16468)[0] == 0x24c
name = struct.unpack_from('<I', binary, 0xf16464)[0]
assert binary[name:binary.index(b'\0', name)] == b'm_iTeamNum'

server = (ROOT / 'game/server/terror/Music.cpp').read_text()
mode = (ROOT / 'game/server/terror/Director/DirectorScavengeMode.cpp').read_text()
client = (ROOT / 'game/client/terror/c_music.cpp').read_text()
assert '"music_dynamic_scavenge_beat", "1", FCVAR_CHEAT' in server
assert '"music_manager", "1", FCVAR_CHEAT' in server
callback = server[server.index('void CBaseMusic::OnScavengeLevelChange'):
                  server.index('void CBaseMusic::OnBossDefeated')]
assert 'MIN( level, 10 )' in callback
assert 'player->GetTeamNumber() == TEAM_L4D1_SURVIVOR' in callback
assert 'MUSIC_CMD_PLAY' in callback and 'WRITE_STRING( resolved )' in callback
assert 'CSingleUserRecipientFilter filter( player )' in callback
assert 'GetMusicEntity' not in callback and 'IsSurvivor' not in callback
update = mode[mode.index('void CDirectorScavengeMode::UpdateIntensity()'):
              mode.index('void CDirectorScavengeMode::OnOvertimeStart()')]
assert 'player->IsConnected()' in update
assert 'IsSurvivor' not in update and 'IsAlive' not in update and 'IsBot' not in update
assert 'ceilf( TerrorGameRules()->GetRemainingAccumulatedTime() )' in update
scored = mode.split('void CDirectorScavengeMode::OnTeamScoreIncremented', 1)[1].split('\nvoid ', 1)[0]
assert scored.index('AccumulateTime( bonus )') < scored.index('m_nIntensityLevel = 0')
assert update.index('CBaseMusic::OnScavengeLevelChange( player, level )') < update.index(
    'director->NotifyScavengeIntensityChanged( level )')
assert '!V_stricmp( layer.szTrack, "scavengeLevel" )' in client
assert 'const bool engaged = scavenge || survivalStart || main ||' in client
print('Original/source checks passed: Scavenge music cue table, native ConVars, '
      'connected recipients, delivery before Hammer output, client track engagement. '
      'No compiler or game invoked.')

# Original lifecycle callback vtable and its connected-player dispatch helpers.
for slot, address in [(0x68,0x8f4630),(0x6c,0x8f46c0),(0x70,0x8f4750),
                       (0x74,0x8f47e0),(0x78,0x8f4870)]:
    assert struct.unpack_from('<I', binary, 0xceddc8 + slot)[0] == address - 0x10000
# Start call is hidden past a false noreturn boundary in the decompiler.
assert binary[0x8a3902] == 0xe8
assert 0x8a3907 + struct.unpack_from('<i', binary, 0x8a3903)[0] == 0x8a5050
exports = (RETAIL.parents[1] / 'Exports/server.so_ALL_decompiled.cpp').read_text()
def native_function(name):
    a = exports.index('//===== FUN_' + name)
    b = exports.find('//===== ', a + 15)
    return exports[a:b]
for name, slot in [('008b5050','68'),('008b52f0','6c'),('008b51e0','70'),
                    ('008b4f30','74'),('008b4fc0','78')]:
    f = native_function(name)
    assert f'piVar2[0xead] + 0x{slot}' in f
    assert 'piVar2[0x7db] != 2' in f
    assert '+ 0x544' not in f # no team-only recipient selection
for name, cue in [('008f4630','ScavengeRoundStart'),('008f46c0','ScavengeRoundHalftime'),
                  ('008f4750','ScavengeRoundEnd'),('008f47e0','ScavengeOvertimeStart'),
                  ('008f4870','ScavengeOvertimeTimeAdded')]:
    f = native_function(name)
    assert 'FUN_008f0870(param_1,"all",0x3f800000,0)' in f
    assert f'"Event.{cue}"' in f
    assert f'PlayScavengeMusic( "Event.{cue}" )' in mode
transport = server[server.index('void CBaseMusic::PlayModeEvent'):
                   server.index('void CBaseMusic::OnScavengeLevelChange')]
assert transport.index('WRITE_STRING( "all" )') < transport.index('MUSIC_CMD_PLAY')
assert 'WRITE_FLOAT( 1.0f )' in transport and 'WRITE_BYTE( 0 )' in transport
start = mode[mode.index('void CDirectorScavengeMode::OnGameplayStart'):
             mode.index('int CDirectorScavengeMode::GetRoundSetupTimeRemaining')]
assert start.index('PlayScavengeMusic') < start.index('FireScavengeEvent') < start.index('NotifyScavengeDirector')
overtime = mode[mode.index('void CDirectorScavengeMode::OnOvertimeStart'):
                mode.index('void CDirectorScavengeMode::OnOvertimeCancel')]
assert overtime.index('FireScavengeEvent') < overtime.index('PlayScavengeMusic') < overtime.index('NotifyScavengeDirector')
assert 'event->SetBool( "firsthalf", !TerrorGameRules()->IsInSecondHalfOfRound() )' in mode
end = mode.split('void CDirectorScavengeMode::OnRoundEnd()', 1)[1].split('void CDirectorScavengeMode::OnScavengeItemSpawned', 1)[0]
assert end.index('player->AddFlag( FL_FROZEN') < end.index('NotifyScavenge( "scavenge_match_finished" )')
assert end.index('NotifyScavenge( "scavenge_match_finished" )') < end.index('PlayScavengeMusic( "Event.ScavengeRoundEnd" )')
assert end.index('PlayScavengeMusic( "Event.ScavengeRoundEnd" )') < end.index('NotifyScavenge( "scavenge_round_finished" )')
print('Lifecycle checks passed: original start/halftime/end/overtime callbacks, native recipients, ordered stop/play and Hammer dispatch.')

assert 'FUN_00506670' in native_function('008f38b0')
assert '"scavenge"' in native_function('00506670')
exit_source = server[server.index('if ( !m_bLeftInitialSafety && !m_bInSaferoom'):
                     server.index('const bool introHasPriority')]
assert exit_source.index('!TerrorGameRules()->IsScavengeMode()') < exit_source.index('StopPlaying( FStrEq( GetTerrorStartMusicEvent()')
# Retail's first beat at the default 90-second clock is level 9. It and
# level 10 deliberately have no MusicTagTrack; don't invent silent masters.
import sys
sys.path.insert(0, str(ROOT / 'porting/tools'))
# The raw authored clauses document why the self-tagged later levels can start.
catalog = (ROOT.parent / 'game/left4dead3/scripts/game_sounds_music.txt').read_text()
for level in ['09', '10']:
    a = catalog.index('"Event.ScavengeLevel_' + level + '"')
    b = catalog.index('\n}', a)
    clause = catalog[a:b]
    assert '//\t\t"MusicTagTrack"' in clause
print('Scavenge checkpoint guard and authored initial-beat checks passed.')
