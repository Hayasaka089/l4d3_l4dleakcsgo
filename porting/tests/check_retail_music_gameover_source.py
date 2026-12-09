"""Original GeneralCommand GameOver and HUD/music separation, without building."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
EXPORTS = Path('C:/ReverseEngineering/L4D2')
server_native = (EXPORTS / 'Server/Exports/server.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
client_native = (EXPORTS / 'Client/Exports/client.so_ALL_decompiled.cpp').read_text(encoding='utf-8')
def function(text, name):
    a = text.index('//===== FUN_' + name)
    b = text.find('//===== ', a + 15)
    return text[a:b]
command = function(client_native,'007e8400')
assert 'FUN_0090c790(param_2,"GameOver")' in command
assert '*(undefined1 *)(param_1 + 0x3c) = 1' in command
assert 'StopSound' not in command
for name, cue in [('008f5150','ScenarioWin'),('008f5220','SafeRoom'),('008f52f0','ScenarioLose')]:
    native = function(server_native,name)
    assert native.index('FUN_008f0870') < native.index('"GameOver"') < native.index('"Event.' + cue + '"')
play = function(client_native,'007e85b0')
assert 'param_1 + 0x3c' in play and 'MusicParameters' in play
assert 'GAME OVER: %s' in play
server = (ROOT / 'game/server/terror/Music.cpp').read_text(encoding='utf-8')
client = (ROOT / 'game/client/terror/c_music.cpp').read_text(encoding='utf-8')
hud = (ROOT / 'game/client/terror/hud/StatsCrawl.cpp').read_text(encoding='utf-8')
assert 'SendMusicCmd( MUSIC_CMD_GAME_OVER, "GameOver" )' in server
handler = client[client.index('void C_Music::HandleMusicCmd'):client.index('void C_Music::PlayMusicEvent')]
assert 'case MUSIC_CMD_GAME_OVER:\n\t\tm_bMissionEnded = true;' in handler
assert 'BeginCampaignCredits' not in handler and 'StopAllMusic' not in handler[:handler.index('case MUSIC_CMD_STOP_ALL')]
assert '( m_bMissionEnded || ( TerrorGameRules() && TerrorGameRules()->IsFinaleEscapeCommitted() ) ) &&\n\t     !( pEvent->nParameters & MUSIC_PARAM_AFTER_MISSION_END )' in client
for obsolete in ['g_bCampaignCreditsActive','g_bCampaignWinMusicStarted','GetActiveSounds( sounds );\n\tfor ( int i = 0; i < sounds.Count(); ++i )\n\t\tif ( sounds[i].m_nGuid != creditsGuid )']:
    assert obsolete not in client
assert 'CampaignCredits' not in hud and '#include "c_music.h"' not in hud
# Removing a HUD audio owner must also remove the unused API declarations.
header = (ROOT / 'game/client/terror/c_music.h').read_text(encoding='utf-8')
assert 'BeginCampaignCredits' not in header and 'TerrorCampaignCredits' not in header
for rel in ['game/server/terror/TerrorPlayer.cpp','game/server/terror/Director.cpp']:
    text = (ROOT / rel).read_text(encoding='utf-8')
    marker = 'pMusic->OnGameOver();'
    assert marker in text
    a = text.index(marker)
    assert text.rfind('pMusic->StopPlaying(',0,a) >= 0
    assert text.index('pMusic->PlayEvent(',a) > a
survival = (ROOT / 'game/server/terror/Director/DirectorSurvivalMode.cpp').read_text(encoding='utf-8')
end_survival = survival[survival.index('void CDirectorSurvivalMode::EndSurvivalRound('):
                        survival.index('void CDirectorSurvivalMode::ShowResults(')]
assert end_survival.index('music->StopPlaying(') < end_survival.index('music->OnGameOver();')
assert 'music->PlayEvent(' not in end_survival
# No extra random-wave draw: metadata and the emitted sample are the same.
fallback = client[client.index('if ( !pEvent )'):client.index('const char *pszTrack = pEvent->szTrack')]
assert 'if ( m_bMissionEnded || ( TerrorGameRules() && TerrorGameRules()->IsFinaleEscapeCommitted() ) ||\n\t\t     ( local && !local->IsAlive() ) )' in fallback
assert 'V_strcpy_safe( layer.szWave, params.soundname )' in fallback
assert 'EmitMusicSound( layer.szWave, params.volume' in fallback
assert 'EmitMusicSound( pszEventName' not in fallback
print('Passed original/source GameOver order/state, authored mission-end gate, HUD audio decoupling and consistent fallback wave selection. No compiler/game invoked.')
