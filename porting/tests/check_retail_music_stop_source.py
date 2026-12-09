"""Native event-vs-track stop routing and checkpoint exit rules. No compiler."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
exports = Path('C:/ReverseEngineering/L4D2')
server_native = (exports / 'Server/Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
client_native = (exports / 'Client/Exports/client.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
def function(text, name):
    a = text.index('//===== FUN_' + name)
    b = text.find('//===== ', a + 15)
    return text[a:b]
stop = function(client_native,'007e7fd0')
assert "if (param_4 == '\\0')" in stop
assert 'Music::STOPTRACK' in stop
assert 'FUN_007edcf0' in stop and 'FUN_007edc40' in stop
# Both routes pass false as clip force. The outer bool selects the route.
assert 'FUN_007edcf0(*(undefined4 *)(param_1 + 4),param_2,param_3,0)' in stop
assert 'FUN_007edc40(*(undefined4 *)(param_1 + 4),&DAT_00c06698,param_2,param_3,0)' in stop
assert 'FUN_0090c790(param_2,"Checkpoint")' in stop
assert 'param_1 + 0x44,0x40a00000,0' in stop
for name, checkpoint in [('008f3590','checkpoint_0'),('008f38b0','checkpoint_2')]:
    assert f'"{checkpoint}",0x40400000,0' in function(server_native,name)
assert '"all",0x3f800000,0' in function(server_native,'008f5220')
for name in ['008f5150','008f52f0']:
    assert '"all",0xbf800000,0' in function(server_native,name)
assert '"tank",0x40000000,1' in function(server_native,'008f3b70')
server = (ROOT / 'game/server/terror/Music.cpp').read_text(encoding='utf-8')
header = (ROOT / 'game/server/terror/Music.h').read_text(encoding='utf-8')
client = (ROOT / 'game/client/terror/c_music.cpp').read_text(encoding='utf-8')
shared = (ROOT / 'game/shared/terror/music_shared.h').read_text(encoding='utf-8')
assert 'bool bStopTrack' in header and 'bool bForce' not in header
transport = server[server.index('void CBaseMusic::StopPlaying'):
                   server.index('void CBaseMusic::PlayModeEvent')]
assert 'WRITE_BYTE( bStopTrack ? MUSIC_CMD_STOP_TRACK : MUSIC_CMD_STOP_EVENT )' in transport
assert 'WRITE_FLOAT( flFadeOut )' in transport and 'WRITE_BYTE( 0 )' in transport
assert 'bForce ? 1 : 0' not in transport
assert 'SendMusicCmd( MUSIC_CMD_STOP_TRACK, pszTrackName )' in server
assert 'MUSIC_CMD_STOP_TRACK = 7' in shared
handler = client[client.index('void C_Music::HandleMusicCmd'):client.index('void C_Music::PlayMusicEvent')]
assert 'nCommand == MUSIC_CMD_STOP_TRACK ? MUSIC_STOP_TRACK : MUSIC_STOP_EVENT' in handler
assert 'StopTrackByName( m_szCheckpointTrack, 5.0f, false, MUSIC_STOP_TRACK )' in handler
assert 'cmd ==' not in handler
assert 'return !V_stricmp( name, event );' in client
assert 'return !V_stricmp( name, track );' in client
assert 'target != MUSIC_STOP_TRACK && !V_stricmp( name, "all" )' in client
assert 'V_strcpy_safe( m_szCheckpointTrack, pszTrack )' in client
player = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')
assert 'StopPlaying( "all", chapterTransition ? 1.0f : -1.0f, false )' in player
for rel in ['game/server/terror/Director.cpp','game/server/terror/Director/DirectorSurvivalMode.cpp']:
    assert 'StopPlaying( "all", -1.0f, false )' in (ROOT / rel).read_text(encoding='utf-8')
print('Passed native/source stop event vs track selector (not force), exact target scopes, Tank 2s fade, checkpoint 3s request/5s client exit, and mission exit defaults. No compiler/game invoked.')
