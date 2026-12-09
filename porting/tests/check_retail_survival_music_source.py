"""Original Survival music callback and dispatch; no build or game required."""
from pathlib import Path
import struct
import sys
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'porting/tools'))
from audit_l4d2_native_outputs import RETAIL
binary = RETAIL.read_bytes()
exports = (RETAIL.parents[1] / 'Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
def function(name):
    a = exports.index('//===== FUN_' + name)
    b = exports.find('//===== ', a + 15)
    return exports[a:b]
assert struct.unpack_from('<I',binary,0xceddc8 + 0x2c)[0] == 0x8e3820
native = function('008f3820')
assert 'FUN_008f0870(param_1,"all",0x3f800000,0)' in native
assert '"Event.SurvivalStart"' in native
player_native = function('009aa1b0')
assert 'param_1 + 0x3ff0' in player_native
assert 'param_1 + 0x3ab4) + 0x2c' in player_native
recipients = function('008c0e80')
assert 'FUN_009aa1b0(piVar2)' in recipients and 'piVar2[0x7db] != 2' in recipients
# The actual start calls the per-player helper before emitting the game event.
assert binary[0x8afbab] == 0xe8
assert 0x8afbb0 + struct.unpack_from('<i',binary,0x8afbac)[0] == 0x8b0e80
assert binary[12676083:binary.index(b'\0',12676083)] == b'survival_round_start'
server = (ROOT / 'game/server/terror/Music.cpp').read_text(encoding='utf-8')
player = (ROOT / 'game/server/terror/TerrorPlayer.cpp').read_text(encoding='utf-8')
mode = (ROOT / 'game/server/terror/Director/DirectorSurvivalMode.cpp').read_text(encoding='utf-8')
client = (ROOT / 'game/client/terror/c_music.cpp').read_text(encoding='utf-8')
a = player.index('void CTerrorPlayer::OnSurvivalStart()')
b = player.index('void CTerrorPlayer::OnFinaleStart()',a)
callback = player[a:b]
assert callback.index('m_bWasPresentAtSurvivalStart = true') < callback.index('CBaseMusic::PlayModeEvent')
assert 'CBaseMusic::PlayModeEvent( this, "Event.SurvivalStart" )' in callback
start = mode[mode.index('void CDirectorSurvivalMode::OnSurvivalRoundStarted'):
             mode.index('void CDirectorSurvivalMode::StartSurvivalPanicEvent')]
loop = start[start.index('// Native start visits'):start.index('// --- Fire game event ---')]
assert 'player->IsConnected()' in loop
assert 'IsAlive' not in loop and 'TEAM_SURVIVOR' not in loop and 'IsBot' not in loop
assert start.count('player->OnSurvivalStart()') == 1
assert 'PlayEvent( "Event.SurvivalStart" )' not in start
assert 'OnMegaMobSpawned' not in start # no synthetic horde notice before any spawn
transport = server[server.index('void CBaseMusic::PlayModeEvent'):
                   server.index('void CBaseMusic::OnScavengeLevelChange')]
assert transport.index('!music_manager.GetBool()') < transport.index('MUSIC_CMD_STOP_EVENT')
assert transport.index('WRITE_FLOAT( 1.0f )') < transport.index('MUSIC_CMD_PLAY')
assert 'const bool survivalStart = !V_stricmp( layer.szEvent, "Event.SurvivalStart" )' in client
print('Passed original/source Survival participation -> Music callback, 1s stop/play, connected recipients, start event order and no invented horde activation. No compiler/game invoked.')
